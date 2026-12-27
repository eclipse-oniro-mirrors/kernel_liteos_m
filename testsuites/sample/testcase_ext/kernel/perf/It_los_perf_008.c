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

/* Never a task id: LOSCFG_BASE_CORE_TSK_LIMIT ids exist, numbered from 0. */
#define PERF_TEST_BOGUS_TASK    (LOSCFG_BASE_CORE_TSK_LIMIT + 1)

/*
 * @tc.name      ItLosPerf008
 * @tc.desc      verify the task whitelist of LOS_PerfConfig: events of a task outside the
 *               list are counted but not sampled, the running task is sampled once listed,
 *               taskIdsNr above PERF_MAX_FILTER_TSKS is clamped to the list size
 * @tc.coverage branch: los_perf.c LOS_PerfConfig task filter / OsPerfTaskFilter
 */
static UINT32 Testcase(VOID)
{
    UINT64 countDelta = 0;
    UINT32 len;
    UINT32 ret;
    UINT32 i;
    UINT32 taskId;
    UINT32 curTask = LOS_CurTaskIDGet();
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE, PERF_RECORD_TID);

    attr.taskFilterEnable = TRUE;
    attr.taskIdsNr = 1;
    attr.taskIds[0] = PERF_TEST_BOGUS_TASK;

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: running task outside the whitelist: counted, not sampled */
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead();
    len = PerfTestSwSample(TASK_SWITCH, 4, &countDelta);
    ICUNIT_GOTO_EQUAL(countDelta, 4, countDelta, EXIT);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Pos: running task whitelisted: every event is sampled with its task id */
    LOS_PerfStop();
    attr.taskIds[0] = curTask;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead();
    len = PerfTestSwSample(TASK_SWITCH, 4, NULL);
    ICUNIT_GOTO_EQUAL(len, 4 * PERF_TEST_TID_SIZE, len, EXIT);
    for (i = 0; i < 4; i++) {
        taskId = PerfTestGet32(g_perfTestRead + i * PERF_TEST_TID_SIZE);
        ICUNIT_GOTO_EQUAL(taskId, curTask, taskId, EXIT);
    }

    /* F-Pos: taskIdsNr above PERF_MAX_FILTER_TSKS is clamped to the list size, so the
     * running task is found at the last kept index */
    LOS_PerfStop();
    for (i = 0; i < PERF_MAX_FILTER_TSKS; i++) {
        attr.taskIds[i] = PERF_TEST_BOGUS_TASK;
    }
    attr.taskIds[PERF_MAX_FILTER_TSKS - 1] = curTask;
    attr.taskIdsNr = PERF_MAX_FILTER_TSKS + 4;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead();
    len = PerfTestSwSample(TASK_SWITCH, 4, NULL);
    ICUNIT_GOTO_EQUAL(len, 4 * PERF_TEST_TID_SIZE, len, EXIT);

    /* F-Inv: ... and it is not found when it is absent from the (clamped) list */
    LOS_PerfStop();
    attr.taskIds[PERF_MAX_FILTER_TSKS - 1] = PERF_TEST_BOGUS_TASK;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead();
    len = PerfTestSwSample(TASK_SWITCH, 4, NULL);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    LOS_PerfStop();
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf008(VOID)
{
    TEST_ADD_CASE("ItLosPerf008", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
