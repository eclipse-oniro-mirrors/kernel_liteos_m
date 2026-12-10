/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted under the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 * conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO
 * EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* ItLosBoxBUsrSwtmr001 - swtmr round trip in boxB user mode: two periodic
 * timers with distinct handlers (one carrying a non-unit arg), firing counts
 * and the arg relation verified, then a clean stop+delete. Runs on the timer
 * task the test entry brought up (BoxSwtmrInit); the box's
 * LOSCFG_BOXB_SWT_LIMIT of 2 fits exactly this pair. Ported from the demo
 * entry's swtmr check; the destroy-with-running-timers aspect lives in the
 * kernel box suite's lifecycle case It_los_box_016. */

#include "It_los_boxB_usr_util.h"   /* osTest.h + usr syscalls.h + boxes_conf.h */

static volatile UINT32 g_swtA = 0;
static volatile UINT32 g_swtBn = 0;
static volatile UINT32 g_swtB = 0;

static VOID SwtHandlerA(UINTPTR arg)
{
    (VOID)arg;
    g_swtA++;
}

/* arg carries 100: g_swtB must stay exactly 100 * the firing count */
static VOID SwtHandlerB(UINTPTR arg)
{
    g_swtBn++;
    g_swtB += (UINT32)arg;
}

static UINT32 TestCase(VOID)
{
    UINT32 idA = 0;
    UINT32 idB = 0;
    UINT32 r1;
    UINT32 r2;
    UINT32 r3;
    UINT32 r4;
    UINT32 bad = 0;

    r1 = LOS_SwtmrCreate(200, LOS_SWTMR_MODE_PERIOD, SwtHandlerA, &idA, 0);
    r2 = LOS_SwtmrCreate(200, LOS_SWTMR_MODE_PERIOD, SwtHandlerB, &idB, (UINTPTR)100);
    r3 = LOS_SwtmrStart(idA);
    r4 = LOS_SwtmrStart(idB);
    ICUNIT_ASSERT_EQUAL(r1, LOS_OK, r1);
    ICUNIT_ASSERT_EQUAL(r2, LOS_OK, r2);
    ICUNIT_ASSERT_EQUAL(r3, LOS_OK, r3);
    ICUNIT_ASSERT_EQUAL(r4, LOS_OK, r4);

    /* 1500 ticks at a 200-tick period: at least 2 firings each expected. */
    (VOID)LOS_TaskDelay(1500);
    if (g_swtA < 2U) {
        bad++;
    }
    if (g_swtBn < 2U) {
        bad++;
    }
    if (g_swtB != (g_swtBn * 100U)) {
        bad++;
    }

    /* Clean teardown: the box keeps running (later cases + the anchor park),
     * and the ResLeak accounting must not see a leaked timer. */
    r1 = LOS_SwtmrStop(idA);
    r2 = LOS_SwtmrStop(idB);
    r3 = LOS_SwtmrDelete(idA);
    r4 = LOS_SwtmrDelete(idB);
    if ((r1 != LOS_OK) || (r2 != LOS_OK) || (r3 != LOS_OK) || (r4 != LOS_OK)) {
        bad++;
    }

    ICUNIT_ASSERT_EQUAL(bad, 0, bad);
    return LOS_OK;
}

VOID ItLosBoxBUsrSwtmr001(VOID)
{
    TEST_ADD_CASE("ItLosBoxBUsrSwtmr001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
