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

#ifndef _LOS_PM_PRI_H
#define _LOS_PM_PRI_H

#include "los_pm.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifdef LOSCFG_KERNEL_PM

typedef struct {
    LOS_SysSleepEnum  pmMode;
    LOS_SysSleepEnum  sysMode;
    UINT16            lock;
    BOOL              isWake;
    LosPmDevice       *device;
    LosPmSysctrl      *sysctrl;
    LosPmTickTimer    *tickTimer;
#if (LOSCFG_BASE_CORE_TICK_WTIMER == 0)
    UINT64            enterSleepTime;
#endif
    LOS_DL_LIST       lockList;
} LosPmCB;

extern LosPmCB g_pmCB;

#if (LOSCFG_BASE_CORE_TICK_WTIMER == 0)
/* Shared post-sleep tick compensation (los_pm.c): used by both the
 * layered deepsleep path and the framework tick-timer path. */
extern VOID OsPmTickCompensate(LosPmCB *pm, UINT32 sleepCycles);
#endif

#define CALL_FUNC_NO_RETURN(ops, func, ...) do { \
        if (((ops).func != NULL)) {              \
            (ops).func(__VA_ARGS__);             \
        }                                        \
    } while (0)

#define RUNOPS_CALL_FUNC_VOID(func, ...) CALL_FUNC_NO_RETURN((*g_pmCB.sysctrl), func, __VA_ARGS__)

#endif /* LOSCFG_KERNEL_PM */

UINT32 OsPmInit(VOID);

#ifdef LOSCFG_KERNEL_PM
BOOL OsIsPmMode(VOID);
#else
STATIC INLINE BOOL OsIsPmMode(VOID)
{
    return FALSE;
}
#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _LOS_PM_PRI_H */
