/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* Direct tests of the math rounding family and the classification macros. */

#include <math.h>
#include <float.h>



#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixMathRoundFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixMathRoundFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixMathRoundFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixMathRoundFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* @brief Tests testMathRoundFamily001. */
LITE_TEST_CASE(PosixMathRoundFuncTestSuite, testMathRoundFamily001, Function | MediumTest | Level1)
{
    ICUNIT_ASSERT_EQUAL(floor(2.7), 2.0, 0);
    ICUNIT_ASSERT_EQUAL(floor(-2.7), -3.0, 0);
    ICUNIT_ASSERT_EQUAL(floor(0.0), 0.0, 0);
    ICUNIT_ASSERT_EQUAL(floor(-0.5), -1.0, 0);
    ICUNIT_ASSERT_EQUAL(floor(1e-300), 0.0, 0);
    ICUNIT_ASSERT_EQUAL(floor(INFINITY), INFINITY, 0);
    ICUNIT_ASSERT_EQUAL(floor(-INFINITY), -INFINITY, 0);

    ICUNIT_ASSERT_EQUAL(round(2.5), 3.0, 0);
    ICUNIT_ASSERT_EQUAL(round(-2.5), -3.0, 0);
    ICUNIT_ASSERT_EQUAL(round(2.4), 2.0, 0);
    ICUNIT_ASSERT_EQUAL(round(-2.4), -2.0, 0);
    ICUNIT_ASSERT_EQUAL(round(0.0), 0.0, 0);

    ICUNIT_ASSERT_EQUAL(fabs(-3.5), 3.5, 0);
    ICUNIT_ASSERT_EQUAL(fabs(3.5), 3.5, 0);
    return 0;
}

/* @brief Tests testMathClassify001. */
LITE_TEST_CASE(PosixMathRoundFuncTestSuite, testMathClassify001, Function | MediumTest | Level1)
{
    ICUNIT_ASSERT_EQUAL(isnan(1.5), 0, 0);
    ICUNIT_ASSERT_EQUAL(isinf(1.5), 0, 0);
    ICUNIT_ASSERT_EQUAL(isfinite(1.5), 1, 0);
    ICUNIT_ASSERT_EQUAL(signbit(1.5), 0, 0);
    ICUNIT_ASSERT_EQUAL(fpclassify((double)1.5), FP_NORMAL, 0);

    ICUNIT_ASSERT_EQUAL(signbit(-1.5), 1, 0);
    ICUNIT_ASSERT_EQUAL(isfinite(-1.5), 1, 0);

    /* +inf/-inf */
    ICUNIT_ASSERT_EQUAL(isinf(INFINITY), 1, 0);
    ICUNIT_ASSERT_EQUAL(isinf(-INFINITY), 1, 0);
    ICUNIT_ASSERT_EQUAL(isnan(INFINITY), 0, 0);
    ICUNIT_ASSERT_EQUAL(isfinite(INFINITY), 0, 0);
    ICUNIT_ASSERT_EQUAL(fpclassify((double)INFINITY), FP_INFINITE, 0);
    ICUNIT_ASSERT_EQUAL(signbit(-INFINITY), 1, 0);

    /* NaN */
    ICUNIT_ASSERT_EQUAL(isnan(NAN), 1, 0);
    ICUNIT_ASSERT_EQUAL(isnan(-NAN), 1, 0);
    ICUNIT_ASSERT_EQUAL(isinf(NAN), 0, 0);
    ICUNIT_ASSERT_EQUAL(isfinite(NAN), 0, 0);
    ICUNIT_ASSERT_EQUAL(fpclassify((double)NAN), FP_NAN, 0);

    /* +/-0 */
    ICUNIT_ASSERT_EQUAL(signbit(-0.0), 1, 0);
    ICUNIT_ASSERT_EQUAL(signbit(0.0), 0, 0);
    ICUNIT_ASSERT_EQUAL(fpclassify((double)0.0), FP_ZERO, 0);
    ICUNIT_ASSERT_EQUAL(isfinite(0.0), 1, 0);

    ICUNIT_ASSERT_EQUAL(isfinite(DBL_MIN / 2), 1, 0);

    ICUNIT_ASSERT_EQUAL(__fpclassify((double)NAN), FP_NAN, 0);
    ICUNIT_ASSERT_EQUAL(__fpclassify((double)INFINITY), FP_INFINITE, 0);
    return 0;
}

RUN_TEST_SUITE(PosixMathRoundFuncTestSuite);

void PosixMathRoundFuncTest(void)
{
    LOG("begin PosixMathRoundFuncTest....");
    RUN_ONE_TESTCASE(testMathRoundFamily001);
    RUN_ONE_TESTCASE(testMathClassify001);

    return;
}
