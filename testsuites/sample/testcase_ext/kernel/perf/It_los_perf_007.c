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
 * @tc.name      ItLosPerf007
 * @tc.desc      verify counting without sampling (needSample == FALSE): no section header,
 *               no sample records, events still counted; events ignored once stopped
 * @tc.coverage branch: los_perf.c LOS_PerfStart needSample / OsPerfHandleOverFlow needSample
 *                     perf_sw_pmu.c OsPerfSwStop
 */
static UINT32 Testcase(VOID)
{
    UINT64 countDelta = 0;
    UINT32 len;
    UINT32 ret;
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, FALSE,
                                          PERF_RECORD_TID | PERF_RECORD_TYPE);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: without sampling the start writes no section header */
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    len = PerfTestRead();
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Pos: events are counted but no record is written */
    len = PerfTestSwSample(TASK_SWITCH, PERF_TEST_SAMPLE_NUM, &countDelta);
    ICUNIT_GOTO_EQUAL(countDelta, PERF_TEST_SAMPLE_NUM, countDelta, EXIT);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Pos: stop prints the counts (needSample == FALSE path) and keeps them */
    LOS_PerfStop();
    ICUNIT_GOTO_EQUAL(PerfTestEventCount(PERF_EVENT_TYPE_SW), PERF_TEST_SAMPLE_NUM, PERF_TEST_SAMPLE_NUM, EXIT);

    /* F-Inv: events after the stop are neither counted nor recorded */
    len = PerfTestSwSample(TASK_SWITCH, PERF_TEST_SAMPLE_NUM, &countDelta);
    ICUNIT_GOTO_EQUAL(countDelta, 0, countDelta, EXIT);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf007(VOID)
{
    TEST_ADD_CASE("ItLosPerf007", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
