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

/* Start a session and read back what the start buffered, with interrupts masked in between
 * so that no kernel trace point can add a sample to the expected header-only result. */
static UINT32 PerfTestStartRead(UINT32 sectionId)
{
    UINT32 intSave;
    UINT32 len;

    intSave = LOS_IntLock();
    LOS_PerfStart(sectionId);
    len = PerfTestRead();
    LOS_IntRestore(intSave);
    return len;
}

/*
 * @tc.name      ItLosPerf005
 * @tc.desc      verify the LOS_PerfStart / LOS_PerfStop state machine and the section
 *               header: start without config, stop without start, header fields written at
 *               start, config/init/deinit refused while started, second start refused,
 *               restart after stop, stop idempotence, deinit when stopped
 * @tc.coverage interface: LOS_PerfStart / LOS_PerfStop
 * @tc.coverage branch: los_perf.c OsPerfHdrInit
 */
static UINT32 Testcase(VOID)
{
    UINT32 intSave;
    UINT32 len;
    UINT32 lenSecond;
    UINT32 ret;
    UINT32 retConfig;
    UINT32 retInit;
    UINT32 retDeinit;
    CHAR header[PERF_TEST_HDR_SIZE];
    const UINT32 sampleType = PERF_RECORD_TID | PERF_RECORD_TYPE;
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE, sampleType);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: start before any LOS_PerfConfig is refused, no header is written */
    len = PerfTestStartRead(PERF_TEST_SECTION_ID);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Inv: stop without a start is a no-op */
    LOS_PerfStop();
    len = PerfTestRead();
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* Started section. Interrupts stay masked from the start to the last read so that the
     * buffer holds exactly what the calls below write. */
    intSave = LOS_IntLock();
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    len = LOS_PerfDataRead(header, (UINT32)sizeof(header));
    retConfig = LOS_PerfConfig(&attr);
    retInit = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    retDeinit = LOS_PerfDeinit();
    LOS_PerfStart(PERF_TEST_SECTION_ID2);
    lenSecond = PerfTestRead();
    LOS_IntRestore(intSave);

    /* F-Pos: start writes the section header, nothing else */
    ICUNIT_GOTO_EQUAL(len, PERF_TEST_HDR_SIZE, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(header), PERF_DATA_MAGIC_WORD, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(header + sizeof(UINT32)), PERF_EVENT_TYPE_SW, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(header + 2 * sizeof(UINT32)), PERF_TEST_HDR_SIZE, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(header + 3 * sizeof(UINT32)), sampleType, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(header + 4 * sizeof(UINT32)), PERF_TEST_SECTION_ID, len, EXIT);

    /* F-Inv: config, init and deinit are refused while started */
    ICUNIT_GOTO_EQUAL(retConfig, LOS_ERRNO_PERF_STATUS_INVALID, retConfig, EXIT);
    ICUNIT_GOTO_EQUAL(retInit, LOS_ERRNO_PERF_STATUS_INVALID, retInit, EXIT);
    ICUNIT_GOTO_EQUAL(retDeinit, LOS_ERRNO_PERF_STATUS_INVALID, retDeinit, EXIT);

    /* F-Inv: a second start while started is refused, no second header */
    ICUNIT_GOTO_EQUAL(lenSecond, 0, lenSecond, EXIT);

    /* F-Pos: stop, then stop again (no-op) */
    LOS_PerfStop();
    LOS_PerfStop();

    /* F-Pos: restart after a stop carries the new section id */
    len = PerfTestStartRead(PERF_TEST_SECTION_ID2);
    ICUNIT_GOTO_EQUAL(len, PERF_TEST_HDR_SIZE, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + 4 * sizeof(UINT32)), PERF_TEST_SECTION_ID2, len, EXIT);

    LOS_PerfStop();

    /* F-Pos: deinit accepted when stopped */
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf005(VOID)
{
    TEST_ADD_CASE("ItLosPerf005", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
