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

/*
 * Bridge HAL timer drivers (HalClockInit/Start/GetCycles, hal_timer.h) to
 * the liteos_m ArchTickTimer interface, so a generic drivers/timer HAL
 * driver can be the system tick source without a board-specific adapter.
 * By design: init()'s tickHandler is ignored — drivers own their ISR and a
 * non-OsTickHandler handler logs a warning; a driver without one-shot
 * reload degrades tickless to periodic; init() fails unless HalClockIsRunning()
 * confirms the counter is up; lock/unlock are the PM tick-lock pair.
 */

#include "los_timer.h"
#include "los_config.h"
#include "los_debug.h"
#include "los_tick.h"
#include "los_interrupt.h"
#include "asm/interrupt_config.h"
#include "hal_timer.h"
#include "los_tick_pri.h"

#ifdef LOSCFG_TIMER_ARCH_BRIDGE

STATIC UINT64 HalBridgeReload(UINT64 nextResponseTime);

STATIC UINT32 HalBridgeTickStart(HWI_PROC_FUNC handler)
{
    if ((handler != NULL) && (handler != (HWI_PROC_FUNC)OsTickHandler)) {
        PRINT_WARN("tick handler %p ignored: HAL drivers own their ISR\n", handler);
    }

    if ((LOSCFG_BASE_CORE_TICK_PER_SECOND == 0) ||
        (LOSCFG_BASE_CORE_TICK_PER_SECOND > OS_SYS_CLOCK)) {
        return LOS_ERRNO_TICK_PER_SEC_TOO_SMALL;   /* arch SysTickStart parity */
    }

    /* Publish g_sysClock before HalClockStart consumes OS_CYCLE_PER_TICK. */
    g_sysClock = OS_SYS_CLOCK;

    HalClockInit();
    HalClockStart();

    /* HAL start() is void; fail the boot loudly if the counter never came
     * up (e.g. reload out of the driver's range) — arch parity. */
    if (!HalClockIsRunning()) {
        return LOS_ERRNO_TICK_NO_HWTIMER;
    }
    return LOS_OK;
}

STATIC UINT64 HalBridgeGetCycle(UINT32 *period)
{
    if (period != NULL) {
        *period = HalClockGetReloadValue();
    }
    return HalClockGetCycles();
}

/* Periodic tick is the correct quantum for drivers without one-shot reload. */
__attribute__((weak)) UINT32 HalClockGetReloadValue(VOID)
{
    return (UINT32)OS_CYCLE_PER_TICK;
}

/* No-op default: drivers with one-shot reload provide a strong definition. */
__attribute__((weak)) VOID HalClockTickTimerReload(UINT32 cycles)
{
    (VOID)cycles;
}

/* PM tick-lock pair: counter must be stopped across sleep (arch parity). */
__attribute__((weak)) VOID HalClockTickTimerLock(VOID)
{
}

__attribute__((weak)) VOID HalClockTickTimerUnlock(VOID)
{
}

/* No status bit? Claim running; drivers with a control reg provide a strong check. */
__attribute__((weak)) BOOL HalClockIsRunning(VOID)
{
    return TRUE;
}

/* No ArchEnterSleep here: each HAL driver provides its own. */

STATIC VOID HalBridgeLock(VOID)
{
    HalClockTickTimerLock();
}

STATIC VOID HalBridgeUnlock(VOID)
{
    HalClockTickTimerUnlock();
}

STATIC ArchTickTimer g_halBridgeTickTimer = {
    .freq = OS_SYS_CLOCK,
    .irqNum = OS_TICK_INT_NUM,
    .periodMax = LOSCFG_BASE_CORE_TICK_RESPONSE_MAX,
    .init = HalBridgeTickStart,
    .getCycle = HalBridgeGetCycle,
    .reload = HalBridgeReload,
    .lock = HalBridgeLock,
    .unlock = HalBridgeUnlock,
    .tickHandler = NULL,
};

STATIC UINT64 HalBridgeReload(UINT64 nextResponseTime)
{
    if (nextResponseTime > g_halBridgeTickTimer.periodMax) {
        nextResponseTime = g_halBridgeTickTimer.periodMax;
    }
    HalClockTickTimerReload((UINT32)nextResponseTime);
    return nextResponseTime;
}

/* Weak: a board-level strong provider wins the link. */
__attribute__((weak)) ArchTickTimer *ArchSysTickTimerGet(VOID)
{
    return &g_halBridgeTickTimer;
}

#endif /* LOSCFG_TIMER_ARCH_BRIDGE */
