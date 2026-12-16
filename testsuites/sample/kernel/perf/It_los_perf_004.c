/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "osTest.h"
#include "It_los_perf.h"

/*
 * @tc.name      ItLosPerf004
 * @tc.desc      verify software PMU event validation in LOS_PerfConfig: event id out of
 *               range, zero period, one bad event rejecting the whole list, start refused
 *               without an accepted config, a rejected config withdrawing the previous one,
 *               then the first and last software events accepted together
 * @tc.coverage branch: perf_sw_pmu.c OsPerfSwConfig / los_perf.c OsPerfConfig failure path,
 *                     OsPerfParamValid
 */
static UINT32 Testcase(VOID)
{
    UINT32 intSave;
    UINT32 len;
    UINT32 ret;
    const UINT32 sampleType = PERF_RECORD_TID | PERF_RECORD_TYPE;
    PerfConfigAttr attr = PerfTestSwAttr(0, 1, TRUE, sampleType);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: event id below PERF_COUNT_SW_TASK_SWITCH */
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);

    /* F-Inv: event id == PERF_COUNT_SW_MAX */
    attr = PerfTestSwAttr(PERF_COUNT_SW_MAX, 1, TRUE, sampleType);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);

    /* F-Inv: period 0 */
    attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 0, TRUE, sampleType);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);

    /* F-Inv: one invalid event rejects the whole list */
    attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE, sampleType);
    attr.eventsCfg.events[1].eventId = PERF_COUNT_SW_MAX;
    attr.eventsCfg.events[1].period = 1;
    attr.eventsCfg.eventsNr = 2;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);

    /* F-Inv: no config was accepted so far, LOS_PerfStart is refused and writes no header */
    intSave = LOS_IntLock();
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    len = PerfTestRead();
    LOS_IntRestore(intSave);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Pos: the first and the last software events are accepted together */
    attr.eventsCfg.events[1].eventId = PERF_COUNT_SW_MUX_PEND;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: a config rejected afterwards withdraws the events of the accepted one:
     * nothing is left to sample, so LOS_PerfStart is refused and writes no header */
    attr.eventsCfg.events[0].period = 0;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);
    intSave = LOS_IntLock();
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    len = PerfTestRead();
    LOS_IntRestore(intSave);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Pos: a valid config restores a startable session (header only, nothing sampled yet) */
    attr.eventsCfg.events[0].period = 1;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    intSave = LOS_IntLock();
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    len = PerfTestRead();
    LOS_IntRestore(intSave);
    ICUNIT_GOTO_EQUAL(len, PERF_TEST_HDR_SIZE, len, EXIT);

    LOS_PerfStop();

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf004(VOID)
{
    TEST_ADD_CASE("ItLosPerf004", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
