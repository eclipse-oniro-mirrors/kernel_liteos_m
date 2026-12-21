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
 * @tc.name      ItLosPerf013
 * @tc.desc      verify the kernel event path of the software PMU: the TASK_SWITCH trace
 *               point of the scheduler reaches the PMU through LOS_TRACE / LOS_PERF, a task
 *               switch away and back is recorded as well-formed records
 * @tc.coverage branch: los_sched.c OsSchedTaskSwitch LOS_TRACE(TASK_SWITCH) -> OsPerfHook
 */
static UINT32 Testcase(VOID)
{
    UINT32 len;
    UINT32 ret;
    UINT32 i;
    UINT32 taskId;
    UINT32 eventId;
    UINT32 switched = 0;
    UINT32 curTask = LOS_CurTaskIDGet();
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE,
                                          PERF_RECORD_TID | PERF_RECORD_TYPE);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead(); /* header */

    /* F-Pos: blocking for a tick switches to another task and back: the scheduler emits
     * TASK_SWITCH for both, each one lands in the sample buffer */
    ret = LOS_TaskDelay(1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    len = PerfTestRead();
    ICUNIT_GOTO_NOT_EQUAL(len, 0, len, EXIT);
    ICUNIT_GOTO_EQUAL(len % PERF_TEST_TID_TYPE_SIZE, 0, len, EXIT);
    for (i = 0; i < len / PERF_TEST_TID_TYPE_SIZE; i++) {
        taskId = PerfTestGet32(g_perfTestRead + i * PERF_TEST_TID_TYPE_SIZE);
        eventId = PerfTestGet32(g_perfTestRead + i * PERF_TEST_TID_TYPE_SIZE + sizeof(UINT32));
        ICUNIT_GOTO_EQUAL(eventId, PERF_COUNT_SW_TASK_SWITCH, eventId, EXIT);
        ICUNIT_GOTO_WITHIN_EQUAL(taskId, 0, LOSCFG_BASE_CORE_TSK_LIMIT - 1, taskId, EXIT);
        if (taskId != curTask) {
            switched = 1; /* the trace point runs before the switch-in, so the task that
                             * gave the cpu back to this one is recorded as well */
        }
    }
    ICUNIT_GOTO_EQUAL(switched, 1, switched, EXIT);

    LOS_PerfStop();
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf013(VOID)
{
    TEST_ADD_CASE("ItLosPerf013", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
