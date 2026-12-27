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

static UINT32 g_perfFlushCount;
static UINT32 g_perfNotifyCount;
static VOID *g_perfFlushAddr;
static UINT32 g_perfFlushSize;

static VOID PerfTestFlushHook(VOID *addr, UINT32 size)
{
    g_perfFlushCount++;
    g_perfFlushAddr = addr;
    g_perfFlushSize = size;
}

static VOID PerfTestNotifyHook(VOID)
{
    g_perfNotifyCount++;
}

/*
 * @tc.name      ItLosPerf011
 * @tc.desc      verify the buffer hooks: the flush hook gets (buffer, size) on every read
 *               and write, the notify hook fires once the used size reaches the half-buffer
 *               water mark, and LOS_PerfDeinit drops both hooks
 * @tc.coverage interface: LOS_PerfFlushHookReg / LOS_PerfNotifyHookReg
 * @tc.coverage branch: perf_output.c OsPerfOutPutFlush / OsPerfOutPutEnd / OsPerfOutPutDeinit
 */
static UINT32 Testcase(VOID)
{
    /* Records of 8 bytes in a 256 byte buffer: the water mark (128 bytes) is crossed by the
     * 16th record written after a read. */
    const UINT32 recordsToWaterMark = (PERF_TEST_BUF_SIZE / PERF_BUFFER_WATERMARK_ONE_N) /
                                      PERF_TEST_TID_TYPE_SIZE;
    UINT32 len;
    UINT32 ret;
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE,
                                          PERF_RECORD_TID | PERF_RECORD_TYPE);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfFlushHookReg(PerfTestFlushHook);
    LOS_PerfNotifyHookReg(PerfTestNotifyHook);

    /* F-Pos: a read flushes first, even with nothing buffered */
    g_perfFlushCount = 0;
    g_perfFlushSize = 0;
    len = PerfTestRead();
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);
    ICUNIT_GOTO_EQUAL(g_perfFlushCount, 1, g_perfFlushCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_perfFlushAddr, (VOID *)g_perfTestBuf, g_perfFlushCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_perfFlushSize, PERF_TEST_BUF_SIZE, g_perfFlushSize, EXIT);

    /* F-Pos: every write flushes; the header alone stays below the water mark */
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    ICUNIT_GOTO_EQUAL(g_perfFlushCount, 2, g_perfFlushCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_perfNotifyCount, 0, g_perfNotifyCount, EXIT);
    (VOID)PerfTestRead(); /* header; flush count now 3 */

    /* F-Pos: 8 records (64 bytes) stay below the water mark */
    len = PerfTestSwSample(TASK_SWITCH, recordsToWaterMark / 2, NULL);
    ICUNIT_GOTO_EQUAL(len, (recordsToWaterMark / 2) * PERF_TEST_TID_TYPE_SIZE, len, EXIT);
    ICUNIT_GOTO_EQUAL(g_perfNotifyCount, 0, g_perfNotifyCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_perfFlushCount, 3 + recordsToWaterMark / 2 + 1, g_perfFlushCount, EXIT);

    /* F-Pos: 17 records cross the water mark at the 16th; each write at or above it notifies
     * (the read at the end of the helper consumes them, so the count restarts from zero) */
    len = PerfTestSwSample(TASK_SWITCH, recordsToWaterMark + 1, NULL);
    ICUNIT_GOTO_EQUAL(len, (recordsToWaterMark + 1) * PERF_TEST_TID_TYPE_SIZE, len, EXIT);
    ICUNIT_GOTO_EQUAL(g_perfNotifyCount, 2, g_perfNotifyCount, EXIT);

    /* F-Pos: deinit drops both hooks, a fresh init starts without them */
    LOS_PerfStop();
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    g_perfFlushCount = 0;
    len = PerfTestRead();
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);
    ICUNIT_GOTO_EQUAL(g_perfFlushCount, 0, g_perfFlushCount, EXIT);

    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf011(VOID)
{
    TEST_ADD_CASE("ItLosPerf011", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
