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

/* ItDriverTimer205: argument / state error paths: NULL pointers, bad
 * portId, zero interval, re-init while running, deinit-then-start */
#include "it_driver_timer.h"

/* Summary: TimerInit/TimerStart/TimerSetInterval/TimerStop(NULL); expects OK/TIMER_EINVAL/TIMER_ENODEV/... */
static UINT32 Testcase(VOID)
{
    timerConfig cfg;
    timerDevice *dev = NULL;
    timerDevice *dev2 = NULL;
    int ret;

    (void)memset(&cfg, 0, sizeof(cfg));
    cfg.portId = TIMER_PORT_TIMER1_RK3568;
    cfg.mode = TIMER_MODE_PERIODIC;
    cfg.intervalUs = 10000;

    ret = TimerInit(NULL, &dev);
    ICUNIT_GOTO_EQUAL(ret, TIMER_EINVAL, ret, EXIT);

    ret = TimerInit(&cfg, NULL);
    ICUNIT_GOTO_EQUAL(ret, TIMER_EINVAL, ret, EXIT);

    cfg.portId = 0;
    ret = TimerInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, TIMER_ENODEV, ret, EXIT);

    cfg.portId = 99;
    ret = TimerInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, TIMER_ENODEV, ret, EXIT);

    cfg.portId = TIMER_PORT_TIMER1_RK3568;
    cfg.intervalUs = 0;
    ret = TimerInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, TIMER_EINVAL, ret, EXIT);

    cfg.intervalUs = 10000;
    cfg.mode = 2; /* outside the TIMER_MODE_* enum */
    ret = TimerInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, TIMER_EINVAL, ret, EXIT);
    cfg.mode = TIMER_MODE_PERIODIC;

    ret = TimerInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* re-init of the same running port must be refused */
    ret = TimerStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = TimerInit(&cfg, &dev2);
    ICUNIT_GOTO_EQUAL(ret, TIMER_EBUSY, ret, EXIT);

    ret = TimerSetInterval(dev, 0);
    ICUNIT_GOTO_EQUAL(ret, TIMER_EINVAL, ret, EXIT);

    (void)TimerStop(dev);
    ret = TimerSetInterval(NULL, 1000);
    ICUNIT_GOTO_EQUAL(ret, TIMER_EINVAL, ret, EXIT);

    /* after deinit the handle is dead: TimerStart rejects it on the
     * NULL port check (EINVAL) before any state check */
    ret = TimerDeinit(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = TimerStart(dev);
    ICUNIT_GOTO_EQUAL(ret, TIMER_EINVAL, ret, EXIT);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)TimerStop(dev);
        (void)TimerDeinit(dev);
    }
    return LOS_NOK;
}

VOID ItDriverTimer205(VOID)
{
    TEST_ADD_CASE("ItDriverTimer205", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_TIMER, TEST_LEVEL0, TEST_FUNCTION);
}
