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
 * @tc.name      ItLosPerf006
 * @tc.desc      verify software PMU sampling: period 1 records every event with the task
 *               id and event id, period N records every Nth event while counting all of
 *               them, and the LOS_PERF() macro reaches the same hook
 * @tc.coverage branch: perf_sw_pmu.c OsPerfHook / los_perf.c OsPerfCollectData
 */
static UINT32 Testcase(VOID)
{
    UINT64 countDelta = 0;
    UINT32 intSave;
    UINT32 len;
    UINT32 ret;
    UINT32 i;
    UINT32 taskId;
    UINT32 eventId;
    UINT32 curTask = LOS_CurTaskIDGet();
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE,
                                          PERF_RECORD_TID | PERF_RECORD_TYPE);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    len = PerfTestRead();
    ICUNIT_GOTO_NOT_EQUAL(len, 0, len, EXIT); /* section header */

    /* F-Pos: period 1 records every event, each record carries task id and event id */
    len = PerfTestSwSample(TASK_SWITCH, PERF_TEST_SAMPLE_NUM, &countDelta);
    ICUNIT_GOTO_EQUAL(countDelta, PERF_TEST_SAMPLE_NUM, countDelta, EXIT);
    ICUNIT_GOTO_EQUAL(len, PERF_TEST_SAMPLE_NUM * PERF_TEST_TID_TYPE_SIZE, len, EXIT);
    for (i = 0; i < PERF_TEST_SAMPLE_NUM; i++) {
        taskId = PerfTestGet32(g_perfTestRead + i * PERF_TEST_TID_TYPE_SIZE);
        eventId = PerfTestGet32(g_perfTestRead + i * PERF_TEST_TID_TYPE_SIZE + sizeof(UINT32));
        ICUNIT_GOTO_EQUAL(taskId, curTask, taskId, EXIT);
        ICUNIT_GOTO_EQUAL(eventId, PERF_COUNT_SW_TASK_SWITCH, eventId, EXIT);
    }

    /* F-Pos: period 4 records one sample per four events, every event is still counted */
    LOS_PerfStop();
    attr.eventsCfg.events[0].period = 4;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead();
    len = PerfTestSwSample(TASK_SWITCH, 2 * 4, &countDelta);
    ICUNIT_GOTO_EQUAL(countDelta, 2 * 4, countDelta, EXIT);
    ICUNIT_GOTO_EQUAL(len, 2 * PERF_TEST_TID_TYPE_SIZE, len, EXIT);

    /* F-Pos: the LOS_PERF() macro feeds the same hook */
    LOS_PerfStop();
    attr.eventsCfg.events[0].period = 1;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead();
    intSave = LOS_IntLock();
    for (i = 0; i < 4; i++) {
        LOS_PERF(TASK_SWITCH);
    }
    len = LOS_PerfDataRead(g_perfTestRead, sizeof(g_perfTestRead));
    LOS_IntRestore(intSave);
    ICUNIT_GOTO_EQUAL(len, 4 * PERF_TEST_TID_TYPE_SIZE, len, EXIT);

    LOS_PerfStop();
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf006(VOID)
{
    TEST_ADD_CASE("ItLosPerf006", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
