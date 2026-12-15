/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 * 
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 * 
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 * 
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 * 
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 * 
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* [0]=d8-d15 64B / [64]=TaskContext 68B / [100]=HW frame 32B / [132]=FP 72B; 204B total. */
#include "los_typedef.h"
#include "los_task_pri.h"
#include "los_arch_context.h"
#include "los_arch_interrupt.h"
#include "los_offsets.h"
#include "securec.h"
#include "los_box_pri.h"
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
#include "los_ld_macro_pri.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

extern VOID OsUsrTaskExit(VOID);

#define BOX_USRCTX_FP_GAP   LOS_OFF_SET_OF(EXC_CONTEXT_S, uwR4)
#define BOX_USRCTX_FP_TAIL  (sizeof(EXC_CONTEXT_S) - LOS_OFF_SET_OF(EXC_CONTEXT_S, S0))

_Static_assert(sizeof(TaskContext) == 68,
               "the crafting below reserves both FP areas by hand around a SHORT "
               "TaskContext; a wide one would double-reserve the tail");
_Static_assert((BOX_USRCTX_FP_GAP == 64) && (BOX_USRCTX_FP_TAIL == 72),
               "frame geometry drifted - the crafted context below and the "
               "first-dispatch asm both assume the 204-byte unified layout");
_Static_assert(BOX_USRCTX_FP_GAP == EXC_CTX_FP_GAP,
               "los_offsets.h disagrees with EXC_CONTEXT_S in this TU");
_Static_assert(BOX_USRCTX_FP_TAIL == EXC_CTX_FP_TAIL,
               "los_offsets.h disagrees with EXC_CONTEXT_S in this TU");

/* Is the current task inside a syscall that user code started?
 *
 * A box task traps into the kernel through SVC. The entry (los_svc_entry.S)
 * records the nesting depth on the calling task before the kernel body runs,
 * and the epilogue clears it when the task returns to user mode. So the depth
 * tells whether the pointers a kernel API receives came from user code, even
 * though the kernel body itself already executes privileged. The depth is
 * kept across blocking and rescheduling, so a kernel API that resumes later
 * still validates the pointers it was handed.
 * Declared in los_arch_box.h; the kernel/box code reaches it through
 * IS_USER_ADDR(). */
BOOL IsParamAddrInUserspace(VOID)
{
    const LosTaskCB *task = OsCurrTaskGet();

    return (task != NULL) && (task->syscallNestCnt != 0U);
}

BOOL OsBoxUserStackSizeValid(UINT32 size)
{
    return size >= BOX_USRCTX_FP_GAP + sizeof(TaskContext) + BOX_USRCTX_FP_TAIL;
}

/*
 * Craft the initial user context on the box stack: PC = the real entry,
 * LR = the exit trampoline, INUSER set by the caller. Returns the user
 * stack pointer.
 */
VOID *OsBoxTskUserStackInit(LosTaskCB *taskCB, VOID *userStackBase, UINT32 userStackSize)
{
    TaskContext *userCtx = NULL;
    UINT8 *userStack = (UINT8 *)userStackBase;

    if ((userStack == NULL) ||
        !OsBoxUserStackSizeValid(userStackSize)) {
        return NULL;
    }

    userCtx = (TaskContext *)(userStack + userStackSize - BOX_USRCTX_FP_TAIL - sizeof(TaskContext));
    (VOID)memset_s(userStack,
                   (size_t)(userStackSize - BOX_USRCTX_FP_GAP - sizeof(TaskContext) - BOX_USRCTX_FP_TAIL),
                   (INT32)(OS_TASK_STACK_INIT & 0xFF),
                   (size_t)(userStackSize - BOX_USRCTX_FP_GAP - sizeof(TaskContext) - BOX_USRCTX_FP_TAIL));
    (VOID)memset_s((UINT8 *)userCtx - BOX_USRCTX_FP_GAP,
                   BOX_USRCTX_FP_GAP + sizeof(TaskContext) + BOX_USRCTX_FP_TAIL, 0,
                   BOX_USRCTX_FP_GAP + sizeof(TaskContext) + BOX_USRCTX_FP_TAIL);

    userCtx->uwPriMask = 0;
#ifdef LOSCFG_KERNEL_TASK_ENTRY_VOID_PTR
    userCtx->uwR0 = (UINT32)(UINTPTR)taskCB->args;
#else
    userCtx->uwR0 = taskCB->arg;
#endif
    userCtx->uwLR = (UINT32)(UINTPTR)OsUsrTaskExit | 1;
    userCtx->uwPC = (UINT32)(UINTPTR)taskCB->taskEntry;
    userCtx->uwxPSR = 0x01000000U;           /* thumb */

    return (VOID *)((UINT8 *)userCtx - BOX_USRCTX_FP_GAP);
}

#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
VOID OsBoxTskSetRegByGot(VOID *usrStackSP, UINTPTR gotBase)
{
    /* PendSV restores the first-dispatch register block from the saved SP
     * itself: ldmia {r4-r12} reads it from stackPointer + TASK_CTX_R4 */
    UINT32 *r9 = (UINT32 *)((UINT8 *)usrStackSP +
                            (LOS_OFF_SET_OF(TaskContext, uwR9) - LOS_OFF_SET_OF(TaskContext, uwR4)));

    if (usrStackSP != NULL) {
        *r9 = (UINT32)gotBase;
    }
}
#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */
