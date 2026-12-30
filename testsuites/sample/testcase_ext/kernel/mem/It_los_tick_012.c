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

#include "It_los_mem.h"


static UINT32 ItTickTimerDummyInit(HWI_PROC_FUNC handler)
{
    (VOID)handler;
    return LOS_OK;
}

static UINT64 ItTickTimerDummyGetCycle(UINT32 *period)
{
    if (period != NULL) {
        *period = 0;
    }
    return 0;
}

static UINT64 ItTickTimerDummyReload(UINT64 period)
{
    return period;
}

static VOID ItTickTimerDummyLock(VOID)
{
}

static VOID ItTickTimerDummyUnlock(VOID)
{
}

static VOID ItTickDummyHandler(VOID)
{
}

static UINT32 ItTickFreqSameHandler(UINTPTR param)
{
    (VOID)param;
    return LOS_CyclePerTickGet() * LOSCFG_BASE_CORE_TICK_PER_SECOND;
}

/* Summary: TickTimerRegister(&timer); expects SYS_CLOCK_INVALID/TICK_CFG_INVALID/..., sysClock!=0. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT64 sysClock;
    ArchTickTimer timer;

    timer.freq = LOSCFG_BASE_CORE_TICK_PER_SECOND - 1;
    timer.irqNum = 0;
    timer.periodMax = 0xFFFFFFFF;
    timer.init = ItTickTimerDummyInit;
    timer.getCycle = ItTickTimerDummyGetCycle;
    timer.reload = ItTickTimerDummyReload;
    timer.lock = ItTickTimerDummyLock;
    timer.unlock = ItTickTimerDummyUnlock;
    timer.tickHandler = NULL;
    ret = LOS_TickTimerRegister(&timer, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_CLOCK_INVALID, ret);

    timer.freq = LOS_CyclePerTickGet() * LOSCFG_BASE_CORE_TICK_PER_SECOND;
    timer.irqNum = (INT32)LOSCFG_PLATFORM_HWI_LIMIT + 1;
    ret = LOS_TickTimerRegister(&timer, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TICK_CFG_INVALID, ret);

    /* F-Inv: periodMax=0 -> LOS_ERRNO_TICK_CFG_INVALID(los_tick.c:148-150) */
    timer.irqNum = 0;
    timer.periodMax = 0;
    ret = LOS_TickTimerRegister(&timer, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TICK_CFG_INVALID, ret);

    timer.periodMax = 0xFFFFFFFF;
    timer.init = NULL;
    ret = LOS_TickTimerRegister(&timer, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_HOOK_IS_NULL, ret);

    timer.init = ItTickTimerDummyInit;
    ret = LOS_TickTimerRegister(&timer, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_TIMER_IS_RUNNING, ret);

    ret = LOS_TickTimerRegister(NULL, (HWI_PROC_FUNC)ItTickDummyHandler);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_TIMER_IS_RUNNING, ret);

    ret = LOS_SysTickClockFreqAdjust(ItTickFreqSameHandler, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_CLOCK_INVALID, ret);

    sysClock = LOS_CyclePerTickGet() * LOSCFG_BASE_CORE_TICK_PER_SECOND;
    ICUNIT_ASSERT_NOT_EQUAL(sysClock, 0, sysClock);

    return LOS_OK;
}

VOID ItLosTick012(VOID)
{
    TEST_ADD_CASE("ItLosTick012", TestCase, TEST_LOS, TEST_FN_KERNEL_TIME, TEST_LEVEL1, TEST_FUNCTION);
}
