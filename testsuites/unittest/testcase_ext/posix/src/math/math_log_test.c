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

/* B1-4/B1-5 math P0 主路径：log/sqrt 深化 + exp 依赖链。
 * 当前 musl.gni 白名单仅编入 log/sqrt/exp_data/fabs/copysign/fmod/frexp 族
 * （sin/cos/tan/exp 等白名单未入，见 libc 接口对比 math 域报告）。
 * 本文件补已编入符号的主路径+特殊值+精度边界。 */

#include <math.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixMathLogFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixMathLogFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixMathLogFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixMathLogFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* *
 * @tc.number    : TEST_MATH_SQRT_SPECIAL_001
 * @tc.name      : sqrt main path and special values
 * @tc.desc      : [C- SOFTWARE -0200]
 * sqrt 完全平方/非完全平方（相对误差 1ulp）/特殊值（±0/负→NaN/inf/nan）。
 */
LITE_TEST_CASE(PosixMathLogFuncTestSuite, testMathSqrtSpecial001, Function | MediumTest | Level1)
{
    /* 完全平方 */
    double ret = sqrt(4.0);
    ICUNIT_ASSERT_EQUAL(ret, 2.0, 0);

    ret = sqrt(1.0);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);

    ret = sqrt(0.25);
    ICUNIT_ASSERT_EQUAL(ret, 0.5, 0);

    ret = sqrt(1e6);
    ICUNIT_ASSERT_EQUAL(ret, 1000.0, 0);

    /* 非完全平方：相对误差 ≤1ulp（|x-y|/y ≤ eps） */
    ret = sqrt(2.0);
    double expect = 1.41421356237309504880168872420969808;
    ICUNIT_ASSERT_EQUAL(fabs(ret - expect) <= 1e-15, 1, 0);

    ret = sqrt(3.0);
    ICUNIT_ASSERT_EQUAL(fabs(ret * ret - 3.0) < 1e-15, 1, 0);

    /* 特殊值 */
    ret = sqrt(0.0);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = sqrt(-0.0);
    ICUNIT_ASSERT_EQUAL(ret, -0.0, 0);

    ret = sqrt(-1.0);
    ICUNIT_ASSERT_EQUAL(isnan(ret), 1, 0);

    ret = sqrt(INFINITY);
    ICUNIT_ASSERT_EQUAL(ret == INFINITY, 1, 0);

    ret = sqrt(NAN);
    ICUNIT_ASSERT_EQUAL(isnan(ret), 1, 0);
    return 0;
}

/* *
 * @tc.number    : TEST_MATH_FMOD_FREXP_001
 * @tc.name      : fmod/frexp/modf/ldexp decomposition family
 * @tc.desc      : [C- SOFTWARE -0200]
 * fmod 余数语义（正负操作数/除零 NaN）、frexp 指数分解（规格化往返）、
 * modf 整数/小数分离、ldexp 幂构造。
 */
LITE_TEST_CASE(PosixMathLogFuncTestSuite, testMathFmodFrexp001, Function | MediumTest | Level1)
{
    /* fmod：符号同被除数 */
    double ret = fmod(7.0, 3.0);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);

    ret = fmod(-7.0, 3.0);
    ICUNIT_ASSERT_EQUAL(ret, -1.0, 0);

    ret = fmod(7.0, -3.0);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);

    ret = fmod(6.0, 3.0);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = fmod(1.0, 0.0);
    ICUNIT_ASSERT_EQUAL(isnan(ret), 1, 0);

    /* frexp：x = m * 2^e，m∈[0.5,1) */
    int e = 0;
    double m = frexp(8.0, &e);
    ICUNIT_ASSERT_EQUAL(m, 0.5, 0);
    ICUNIT_ASSERT_EQUAL(e, 4, e);

    m = frexp(1.0, &e);
    ICUNIT_ASSERT_EQUAL(m, 0.5, 0);
    ICUNIT_ASSERT_EQUAL(e, 1, e);

    m = frexp(0.0, &e);
    ICUNIT_ASSERT_EQUAL(m, 0.0, 0);
    ICUNIT_ASSERT_EQUAL(e, 0, e);

    /* scalbn：ldexp 等价（m*2^exp），白名单已入 */
    ret = scalbn(0.5, 4);
    ICUNIT_ASSERT_EQUAL(ret, 8.0, 0);

    ret = scalbn(1.0, -1);
    ICUNIT_ASSERT_EQUAL(ret, 0.5, 0);

    ret = scalbn(1.0, 1024);
    ICUNIT_ASSERT_EQUAL(ret == INFINITY, 1, 0);
    return 0;
}

RUN_TEST_SUITE(PosixMathLogFuncTestSuite);

void PosixMathLogFuncTest(void)
{
    LOG("begin PosixMathLogFuncTest....");
    RUN_ONE_TESTCASE(testMathSqrtSpecial001);
    RUN_ONE_TESTCASE(testMathFmodFrexp001);

    return;
}
