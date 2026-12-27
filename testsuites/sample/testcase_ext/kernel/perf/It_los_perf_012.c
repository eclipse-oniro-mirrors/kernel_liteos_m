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
 * @tc.name      ItLosPerf012
 * @tc.desc      verify LOS_PerfDataRead: nothing to read before init, after deinit or with a
 *               NULL destination / zero size; a partial read returns the requested bytes and
 *               the next read returns the rest
 * @tc.coverage interface: LOS_PerfDataRead
 */
static UINT32 Testcase(VOID)
{
    UINT32 intSave;
    UINT32 len;
    UINT32 lenRest;
    UINT32 lenMore;
    UINT32 ret;
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE, PERF_RECORD_TID);

    /* F-Inv: read before init */
    len = PerfTestRead();
    ICUNIT_ASSERT_EQUAL(len, 0, len);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: NULL destination, zero size */
    len = LOS_PerfDataRead(NULL, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);
    len = LOS_PerfDataRead(g_perfTestRead, 0);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);
    len = LOS_PerfDataRead(NULL, 0);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* header in the buffer, then a partial read, the rest and nothing more. Interrupts stay
     * masked across the sequence so that no kernel trace point appends a sample to the header. */
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    intSave = LOS_IntLock();
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    len = LOS_PerfDataRead(g_perfTestRead, 2 * sizeof(UINT32));
    lenRest = LOS_PerfDataRead(g_perfTestRead, sizeof(g_perfTestRead));
    lenMore = PerfTestRead();
    LOS_IntRestore(intSave);
    ICUNIT_GOTO_EQUAL(len, 2 * sizeof(UINT32), len, EXIT);
    ICUNIT_GOTO_EQUAL(lenRest, PERF_TEST_HDR_SIZE - 2 * sizeof(UINT32), lenRest, EXIT);
    ICUNIT_GOTO_EQUAL(lenMore, 0, lenMore, EXIT);

    LOS_PerfStop();
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: read after deinit */
    len = PerfTestRead();
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf012(VOID)
{
    TEST_ADD_CASE("ItLosPerf012", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
