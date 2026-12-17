/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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

#include "los_typedef.h"
#include "los_task_pri.h"
#include "los_arch_context.h"
#include "los_arch_interrupt.h"
#include "los_box_pri.h"
#include "los_box_dispatch.h"
#include "arch/cpu.h"   /* INT_SIZE_ON_STACK: trap frame pushed on the task stack */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

extern VOID OsUsrTaskExit(VOID);

/* RV32 C ABI: sp is 16-byte aligned at a public interface. */
#define BOX_USR_STACK_ALIGN     16

VOID *OsBoxTskUserStackInit(LosTaskCB *taskCB, VOID *userStackBase, UINT32 userStackSize)
{
    TaskContext *context = (TaskContext *)taskCB->stackPointer;
    UINTPTR userTop;

    if ((userStackBase == NULL) || (userStackSize < BOX_USR_STACK_ALIGN)) {
        return NULL;
    }

    context->mstatus = LOS_MSTATUS_U;
    context->mepc = (UINT32)(UINTPTR)taskCB->taskEntry;
    context->a0 = taskCB->taskId;
    context->a1 = 0;
    context->a2 = 0;
    context->a3 = 0;
    context->ra = (UINT32)(UINTPTR)OsUsrTaskExit;
#ifndef LOSCFG_ARCH_FPU_DISABLE
    context->fcsr = 0x0;      /* fflags/frm start clean */
#endif
    /* Frame slot 2 (the tp word) = mcause the dispatcher writes back before
     * the mret that starts the task: U-mode resume state. */
    context->tp = LOS_MCAUSE_U | LOS_MCAUSE_INT;

    userTop = (((UINTPTR)userStackBase + userStackSize) / BOX_USR_STACK_ALIGN) * BOX_USR_STACK_ALIGN;
    return (VOID *)userTop;
}

/* Declared in los_arch_box.h for kernel/box (los_box_pri.h). */
BOOL IsParamAddrInUserspace(VOID)
{
    const LosTaskCB *task = OsCurrTaskGet();

    /* A non-zero syscall nesting count means the pointer arguments came from
     * user mode. los_ecall_entry.S maintains the count (+1 at HandleSyscall,
     * -1 in OsSyscallEpilogue), as cortex_m does in los_svc_entry.S. */
    return (task != NULL) && (task->syscallNestCnt != 0U);
}

BOOL OsBoxUserStackSizeValid(UINT32 size)
{
    /* No frame is crafted on the user stack at start, but the first ecall or
     * interrupt from U-mode pushes the trap frame there before the switch to
     * the kernel stack: the stack must hold that frame plus one aligned slot. */
    return size >= (INT_SIZE_ON_STACK + BOX_USR_STACK_ALIGN);
}

/* OS_EXC_ACTIVE (kernel/include/los_exc.h), used by the box parameter checks
 * (kernel/box/los_box_param.c) and los_box.c. Exceptions are fatal on this
 * port (los_exc.S raises g_excInfo.nestCnt and the handler never returns),
 * so a raised nestCnt means an exception is being handled. Defined here rather
 * than as a static inline in los_arch_box.h, which would clash with the extern
 * declaration in los_exc.h; every caller is BOX-only code.
 */
BOOL ArchExcActive(VOID)
{
    return (g_excInfo.nestCnt > 0) ? TRUE : FALSE;
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
