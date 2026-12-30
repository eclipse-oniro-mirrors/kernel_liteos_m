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

/* ItDriverTimer207: ISR-context TimerSetInterval: callback shrinks its own period 10ms->5ms, new rate takes effect without deadlock */
#include "it_driver_timer.h"

/* ISR return-code relay: assertions cannot run in interrupt context,
 * so the in-callback TimerSetInterval result lands here and the main
 * task asserts it afterwards (-1 = the shrink never ran). */
static volatile int g_isrSetRet = -1;

static void ItDriverTimer207Cb(void *arg)
{
    ItDriverTimerCtx *c = (ItDriverTimerCtx *)arg;

    c->count++;
    if (c->count == 3) { /* third expiry: shrink 10ms -> 5ms in the ISR */
        g_isrSetRet = TimerSetInterval(c->dev, 5000);
    }
}

/* Summary: TimerInit/TimerStart/TimerStop/TimerDeinit(&cfg); expects OK/1, g_isrSetRet=0. */
static UINT32 Testcase(VOID)
{
    timerConfig cfg;
    timerDevice *dev = NULL;
    ItDriverTimerCtx ctx;
    UINT64 startTick, endTick, expectTicks, diff;
    int ret;

    g_isrSetRet = -1;
    (void)memset(&cfg, 0, sizeof(cfg));
    cfg.portId = TIMER_PORT_TIMER1_RK3568;
    cfg.mode = TIMER_MODE_PERIODIC;
    cfg.intervalUs = 10000; /* 10ms */
    cfg.callback = ItDriverTimer207Cb;
    cfg.callbackArg = &ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    ret = TimerInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ctx.dev = dev;

    ret = TimerStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* two expiries at 10ms, then the third callback shrinks the period
     * to 5ms from inside the ISR (the contract's one ISR-safe call) */
    ret = ItDriverTimerWaitCount(&ctx, 2, 3000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = ItDriverTimerWaitCount(&ctx, 3, 3000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* six expiries at the new 5ms rate must land near 30ms total */
    startTick = (UINT64)LOS_TickCountGet();
    ret = ItDriverTimerWaitCount(&ctx, 9, 3000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    endTick = (UINT64)LOS_TickCountGet();

    /* 6 x 5ms = 30ms, measured across the tick counter */
    {
        UINT64 span = endTick - startTick;

        expectTicks = 30000ULL / IT_TIMER_US_PER_TICK;
        diff = (span > expectTicks) ? span - expectTicks : expectTicks - span;
    }
    ICUNIT_GOTO_EQUAL((diff <= 2), 1, (UINT32)diff, EXIT);

    /* the in-ISR shrink must have succeeded: a deadlock would hang the
     * bounded waits above, a failed call surfaces here */
    ICUNIT_GOTO_EQUAL(g_isrSetRet, 0, g_isrSetRet, EXIT);

    LOS_TaskDelay(1);
    (void)TimerStop(dev);

    ret = TimerDeinit(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)TimerStop(dev);
        (void)TimerDeinit(dev);
    }
    return LOS_NOK;
}

VOID ItDriverTimer207(VOID)
{
    TEST_ADD_CASE("ItDriverTimer207", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_TIMER, TEST_LEVEL0, TEST_FUNCTION);
}
