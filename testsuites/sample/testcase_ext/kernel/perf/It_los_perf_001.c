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
 * @tc.name      ItLosPerf001
 * @tc.desc      verify the LOS_PerfInit / LOS_PerfDeinit lifecycle: sample buffer argument
 *               checks, double init, double deinit and re-init after a deinit
 * @tc.coverage interface: LOS_PerfInit / LOS_PerfDeinit
 */
static UINT32 Testcase(VOID)
{
    UINT32 len;
    UINT32 ret;

    /* Safety net: a perf session left behind by anything else is closed first.
     * LOS_PerfStop / LOS_PerfDeinit only report a status error when there is nothing to do. */
    PerfTestReset();

    /* F-Inv: NULL sample buffer, ring buffer init fails and the module stays PERF_UNINIT */
    ret = LOS_PerfInit(NULL, PERF_TEST_BUF_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_PERF_BUF_ERROR, ret);
    ret = LOS_PerfDeinit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_PERF_STATUS_INVALID, ret);

    /* F-Inv: zero size sample buffer */
    ret = LOS_PerfInit(g_perfTestBuf, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_PERF_BUF_ERROR, ret);

    /* F-Pos: valid buffer, module reaches PERF_STOPED */
    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: nothing is buffered before the first LOS_PerfStart */
    len = PerfTestRead();
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Inv: init twice without a deinit in between */
    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_STATUS_INVALID, ret, EXIT);

    /* F-Pos: deinit brings the module back to PERF_UNINIT */
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: deinit twice */
    ret = LOS_PerfDeinit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_PERF_STATUS_INVALID, ret);

    /* F-Pos: the module can be re-initialised after a deinit */
    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf001(VOID)
{
    TEST_ADD_CASE("ItLosPerf001", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}
