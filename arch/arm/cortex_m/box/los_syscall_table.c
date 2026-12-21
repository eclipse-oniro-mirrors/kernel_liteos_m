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
#include "los_box_pri.h"
#include "los_box_param.h"
#include "los_mux.h"
#include "los_mux_pri.h"
#include "los_memory.h"
#include "los_sem.h"
#include "los_event_sid.h"
#include "los_queue.h"
#include "los_swtmr.h"
#include "los_tick.h"
#include "los_base.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"
#endif
#include "syscalls_num.h"
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
#include "los_ld_dllib_pri.h"
#include "los_ld_modulelib_pri.h"
#endif

/* Kernel UART driver used by the checked syscall entry. */
extern VOID UartPuts(const CHAR *s, UINT32 len, BOOL isLock);
extern INT32 UartPutc(INT32 c, VOID *file);

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef UINTPTR (*SYSCALL_FUNC)(UINTPTR, UINTPTR, UINTPTR, UINTPTR,
                                UINTPTR, UINTPTR, UINTPTR, UINTPTR);

typedef struct {
    SYSCALL_FUNC fn;
    UINT32 perm;
} SyscallEntry;

#define SYSCALL_PERM_ALL 0xFFU

UINT32 LOS_PrintStr(const CHAR *str);
UINT32 LOS_TaskUsrExit(UINT32 ret);
UINT32 LOS_OffsetTest(UINT32 a1, UINT32 a2, UINT32 a3, UINT32 a4,
                      UINT32 a5, UINT32 a6, UINT32 a7, UINT32 a8);

STATIC VOID OsUsrUartPuts(const CHAR *s, UINT32 len, BOOL isLock)
{
    if (OsCheckValidReadAddr((UINTPTR)s, len) == LOS_OK) {
        UartPuts(s, len, isLock);
    }
}

/* Only the syscall table selects the checked user entry. Kernel print paths
 * continue to pass their internal buffers directly to the UART driver. */
#undef UartPuts
#define UartPuts OsUsrUartPuts

#define LITEOS_SYSCALL_DEF(num, ret, name, args...) \
    [num] = { (SYSCALL_FUNC)name, SYSCALL_PERM_ALL },

const SyscallEntry g_syscallTable[LOSCFG_SYSCALL_NUM] = {
#include "syscalls_def.h"
};

UINT32 LOS_PrintStr(const CHAR *str)
{
    CHAR text[128];
    UINT32 len = OsCopyStringFromUser(text, str, sizeof(text));
    UINT32 i;

    if (len == LOS_NOK) {
        return LOS_NOK;
    }
    for (i = 0; i < len; i++) {
        (VOID)UartPutc((INT32)(UINT8)text[i], NULL);
    }
    return len;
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

    if (taskCB == NULL) {
        return LOS_NOK;
    }
    return OsTaskDelete(taskCB->taskId, (UINTPTR)ret);
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
