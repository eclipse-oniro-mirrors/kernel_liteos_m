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
 * @tc.name      ItLosPerf003
 * @tc.desc      verify LOS_PerfConfig PMU type and event number validation: type out of
 *               range, bogus type, eventsNr == 0, then a valid software config
 * @tc.coverage branch: los_perf.c OsPerfConfig pmu lookup / eventsNr check
 */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE, PERF_RECORD_TID);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: type == PERF_EVENT_TYPE_MAX, one past the last defined type */
    attr.eventsCfg.type = PERF_EVENT_TYPE_MAX;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_INVALID_PMU, ret, EXIT);

    /* F-Inv: bogus type value */
    attr.eventsCfg.type = 0xFFFFFFFFU;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_INVALID_PMU, ret, EXIT);

    /* F-Inv: valid type but no event at all */
    attr.eventsCfg.type = PERF_EVENT_TYPE_SW;
    attr.eventsCfg.eventsNr = 0;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);

    /* F-Pos: valid type with one event */
    attr.eventsCfg.eventsNr = 1;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf003(VOID)
{
    TEST_ADD_CASE("ItLosPerf003", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
