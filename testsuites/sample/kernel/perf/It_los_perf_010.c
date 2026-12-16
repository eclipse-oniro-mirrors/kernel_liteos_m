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
 * @tc.name      ItLosPerf010
 * @tc.desc      verify sample drop when the ring buffer runs full: a record that does not
 *               fit in the remaining space is dropped instead of overflowing, the buffered
 *               data stays intact and the capacity is back after a read
 * @tc.coverage branch: perf_output.c OsPerfOutPutBegin / OsPerfOutPutWrite
 */
static UINT32 Testcase(VOID)
{
    UINT32 intSave;
    UINT32 len;
    UINT32 ret;
    UINT32 i;
    /* Records of 8 bytes; the header takes the first 20 bytes of the 64 byte buffer. */
    const UINT32 recordsAfterHeader = (PERF_TEST_SMALL_BUF_SIZE - PERF_TEST_HDR_SIZE) /
                                      PERF_TEST_TID_TYPE_SIZE;
    const UINT32 recordsAlone = PERF_TEST_SMALL_BUF_SIZE / PERF_TEST_TID_TYPE_SIZE;
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE,
                                          PERF_RECORD_TID | PERF_RECORD_TYPE);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_SMALL_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: more events than the buffer can hold: only the records that fit are written */
    intSave = LOS_IntLock();
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    for (i = 0; i < recordsAfterHeader + 4; i++) {
        OsPerfHook(TASK_SWITCH);
    }
    len = LOS_PerfDataRead(g_perfTestRead, sizeof(g_perfTestRead));
    LOS_IntRestore(intSave);
    ICUNIT_GOTO_EQUAL(len, PERF_TEST_HDR_SIZE + recordsAfterHeader * PERF_TEST_TID_TYPE_SIZE, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead), PERF_DATA_MAGIC_WORD, len, EXIT);

    /* F-Pos: everything was consumed by the read */
    len = PerfTestRead();
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Pos: the full capacity is available again and can be filled to the last byte */
    intSave = LOS_IntLock();
    for (i = 0; i < recordsAlone + 1; i++) {
        OsPerfHook(TASK_SWITCH);
    }
    len = LOS_PerfDataRead(g_perfTestRead, sizeof(g_perfTestRead));
    LOS_IntRestore(intSave);
    ICUNIT_GOTO_EQUAL(len, PERF_TEST_SMALL_BUF_SIZE, len, EXIT);

    LOS_PerfStop();
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf010(VOID)
{
    TEST_ADD_CASE("ItLosPerf010", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
