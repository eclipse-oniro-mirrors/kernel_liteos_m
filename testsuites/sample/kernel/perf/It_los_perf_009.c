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

/* Fixed-size sample: cpuid, taskId, eventId, period, timestamp, pc, no call chain. */
#define PERF_TEST_FIXED_TYPES   (PERF_RECORD_CPU | PERF_RECORD_TID | PERF_RECORD_TYPE | \
                                 PERF_RECORD_PERIOD | PERF_RECORD_TIMESTAMP | PERF_RECORD_IP)
#define PERF_TEST_FIXED_SIZE    (5 * sizeof(UINT32) + sizeof(UINT64))

/*
 * @tc.name      ItLosPerf009
 * @tc.desc      verify the sample record layout written by LOS_PerfConfig sampleType: field
 *               order and values of the fixed-size fields (cpuid, taskId, eventId, period,
 *               timestamp, pc), the call chain record bounded by PERF_MAX_CALLCHAIN_DEPTH,
 *               and single-field records
 * @tc.coverage branch: los_perf.c OsPerfCollectData / OsPerfBackTrace
 */
static UINT32 Testcase(VOID)
{
    UINT32 len;
    UINT32 ret;
    UINT32 ipNr;
    UINT32 off;
    UINT32 curTask = LOS_CurTaskIDGet();
    UINT32 cpuId = ArchCurrCpuid();
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE, PERF_TEST_FIXED_TYPES);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: all fixed-size fields, in PerfSampleType order */
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead();
    len = PerfTestSwSample(TASK_SWITCH, 1, NULL);
    ICUNIT_GOTO_EQUAL(len, PERF_TEST_FIXED_SIZE, len, EXIT);
    off = 0;
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + off), cpuId, cpuId, EXIT);
    off += sizeof(UINT32);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + off), curTask, curTask, EXIT);
    off += sizeof(UINT32);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + off), PERF_COUNT_SW_TASK_SWITCH, off, EXIT);
    off += sizeof(UINT32);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + off), 1, off, EXIT);
    off += sizeof(UINT32);
    ICUNIT_GOTO_NOT_EQUAL(PerfTestGet64(g_perfTestRead + off), 0, off, EXIT); /* timestamp */
    off += sizeof(UINT64);
    ICUNIT_GOTO_NOT_EQUAL(PerfTestGet32(g_perfTestRead + off), 0, off, EXIT); /* pc of the caller */

    /* F-Pos: call chain record: pc, ipNr, then ipNr frame addresses; the depth is bounded
     * by PERF_MAX_CALLCHAIN_DEPTH (the board keeps frame pointers) */
    LOS_PerfStop();
    attr.sampleType = PERF_RECORD_IP | PERF_RECORD_CALLCHAIN;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead();
    len = PerfTestSwSample(TASK_SWITCH, 1, NULL);
    ICUNIT_GOTO_NOT_EQUAL(len, 0, len, EXIT);
    ipNr = PerfTestGet32(g_perfTestRead + sizeof(UINT32));
    ICUNIT_GOTO_NOT_EQUAL(ipNr, 0, ipNr, EXIT);
    ICUNIT_GOTO_WITHIN_EQUAL(ipNr, 1, PERF_MAX_CALLCHAIN_DEPTH, ipNr, EXIT);
    ICUNIT_GOTO_EQUAL(len, 2 * sizeof(UINT32) + ipNr * sizeof(UINT32), len, EXIT);

    /* F-Pos: single-field records */
    LOS_PerfStop();
    attr.sampleType = PERF_RECORD_TIMESTAMP;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)PerfTestRead();
    len = PerfTestSwSample(TASK_SWITCH, 1, NULL);
    ICUNIT_GOTO_EQUAL(len, sizeof(UINT64), len, EXIT);

    LOS_PerfStop();
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf009(VOID)
{
    TEST_ADD_CASE("ItLosPerf009", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
