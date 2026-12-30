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

/* ItDriverTimer206: stop semantics and the start/stop state machine: no
 * expiry after stop, a fresh start recounts from zero, stop/start are
 * idempotent */
#include "it_driver_timer.h"

/* Summary: TimerInit/TimerStart/TimerStop/TimerDeinit(&cfg); expects OK, ctx.count=3. */
static UINT32 Testcase(VOID)
{
    timerConfig cfg;
    timerDevice *dev = NULL;
    ItDriverTimerCtx ctx;
    int ret;

    (void)memset(&cfg, 0, sizeof(cfg));
    cfg.portId = TIMER_PORT_TIMER1_RK3568;
    cfg.mode = TIMER_MODE_PERIODIC;
    cfg.intervalUs = 10000; /* 10ms */
    cfg.callback = ItDriverTimerCb;
    cfg.callbackArg = &ctx;
    (void)memset(&ctx, 0, sizeof(ctx));

    ret = TimerInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ctx.dev = dev;

    ret = TimerStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    /* idempotent while running */
    ret = TimerStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = ItDriverTimerWaitCount(&ctx, 3, 2000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = TimerStop(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    /* idempotent while stopped */
    ret = TimerStop(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* 10 periods of silence after the stop */
    LOS_TaskDelay((UINT32)(100000ULL / IT_TIMER_US_PER_TICK));
    ICUNIT_GOTO_EQUAL(ctx.count, 3, ctx.count, EXIT);

    /* a fresh start must recount from zero */
    ctx.count = 0;
    ret = TimerStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = ItDriverTimerWaitCount(&ctx, 3, 2000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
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

VOID ItDriverTimer206(VOID)
{
    TEST_ADD_CASE("ItDriverTimer206", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_TIMER, TEST_LEVEL0, TEST_FUNCTION);
}
