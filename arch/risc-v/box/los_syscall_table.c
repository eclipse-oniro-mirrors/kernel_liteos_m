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

#include "los_typedef.h"
#include "los_task.h"
#include "los_task_pri.h"
#include "los_error.h"
#include "los_debug.h"
#include "los_box_pri.h"
#include "los_mux.h"
#include "los_mux_pri.h"
#include "los_memory.h"
#include "los_sem.h"
#include "los_event_sid.h"
#include "los_queue.h"
#include "los_swtmr.h"
#include "los_tick.h"

#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"
#endif
#include "syscalls_num.h"

extern VOID UartPuts(const CHAR *s, UINT32 len, BOOL isLock);

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef UINTPTR (*SYSCALL_FUNC)(UINTPTR, UINTPTR, UINTPTR, UINTPTR,
                                UINTPTR, UINTPTR, UINTPTR, UINTPTR);

typedef struct {
    SYSCALL_FUNC fn;
    UINT32 perm;
} SyscallEntry;

/* los_ecall_entry.S indexes the table with a 3-bit shift (RV32). */
_Static_assert(sizeof(SyscallEntry) == 8, "g_syscallTable entry geometry assumed by los_ecall_entry.S");

#define SYSCALL_PERM_ALL 0xFFU

UINT32 LOS_PrintStr(const CHAR *str);
UINT32 LOS_TaskUsrExit(UINT32 ret);
UINT32 LOS_OffsetTest(UINT32 a1, UINT32 a2, UINT32 a3, UINT32 a4,
                      UINT32 a5, UINT32 a6, UINT32 a7, UINT32 a8);

#define LITEOS_SYSCALL_DEF(num, ret, name, args...) \
    [num] = { (SYSCALL_FUNC)name, SYSCALL_PERM_ALL },

/* Written by HandleSyscall (M-mode, interrupts off) and read here: the 8th
 * syscall argument. Lives in COMMON_RAM so that the layout keeps it next to
 * the other user-visible globals. */
UINT32 g_syscallArg8 __attribute__((section(".COMMON_DATA")));

const SyscallEntry g_syscallTable[LOSCFG_SYSCALL_NUM] = {
#include "syscalls_def.h"
};

/*
 * Entered through mret from HandleSyscall (los_ecall_entry.S): a0-a5 = the
 * user's arguments, a6 = 0, a7 = the syscall number (the C ABI puts the 8th
 * argument in a7). Runs on the task's kernel stack; returns to
 * OsSyscallEpilogue through ra.
 */

UINTPTR OsExcSyscall(UINTPTR a0, UINTPTR a1, UINTPTR a2, UINTPTR a3,
                     UINTPTR a4, UINTPTR a5, UINTPTR a6, UINTPTR num)
{
    SYSCALL_FUNC fn = NULL;

    if (num < LOSCFG_SYSCALL_NUM) {
        fn = g_syscallTable[num].fn;
    }
    if (fn == NULL) {
        return (UINTPTR)-1;
    }
    /* 8th argument: see los_syscall_entry.S / los_ecall_entry.S. */
    UINTPTR ret = fn(a0, a1, a2, a3, a4, a5, a6, g_syscallArg8);
    (VOID)ret;
    return ret;
}

UINT32 LOS_PrintStr(const CHAR *str)
{
    UINT32 n;

    if (str == NULL) {
        return LOS_NOK;
    }
    for (n = 0; (n < 128U) && (str[n] != '\0'); n++) {
    }
    /* RISC-V boards export UartPuts (board/include/uart.h), not UartPutc. */
    UartPuts(str, n, TRUE);
    return n;
}

UINT32 LOS_OffsetTest(UINT32 a1, UINT32 a2, UINT32 a3, UINT32 a4,
                      UINT32 a5, UINT32 a6, UINT32 a7, UINT32 a8)
{
    if ((a1 == 1) && (a2 == 2) && (a3 == 3) && (a4 == 4) &&
        (a5 == 5) && (a6 == 6) && (a7 == 7) && (a8 == 8)) {
        return 0x12345678U;
    }
    return 0xDEAD0000U | ((a5 & 0xFFU) << 8) | (a8 & 0xFFU);
}

UINT32 LOS_TaskUsrExit(UINT32 ret)
{
    LosTaskCB *taskCB = OsCurrTaskGet();

    (VOID)ret;
    if (taskCB == NULL) {
        return LOS_NOK;
    }
    return LOS_TaskDelete(taskCB->taskId);
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
