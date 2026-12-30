/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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

/*
 */

#include <float.h>
#include <math.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"

#define RET_OK 0
#define TEST_VALUE_X 0
#define TEST_VALUE_Y 1
#define TEST_EXPECTED 2

#if !defined(LOSCFG_ARCH_FPU_DISABLE)
/* Summary: pow with extreme exponents: overflow, underflow and subnormal results. */
/* @brief Tests testMathPowExtreme001. */
LITE_TEST_CASE(PosixMathFuncTestSuite, testMathPowExtreme001, Function | MediumTest | Level1)
{
    double ret;


    ret = pow(2.0, 1100.0);
    ICUNIT_ASSERT_EQUAL(ret, INFINITY, 0);

    ret = pow(2.0, -2000.0);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = pow(1.5, -1750.0);
    ICUNIT_ASSERT_EQUAL(ret > 0.0, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret < DBL_MIN, 1, 0);

    ret = pow(2.0, 1e300);
    ICUNIT_ASSERT_EQUAL(ret, INFINITY, 0);

    ret = pow(2.0, -1e300);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = pow(2.0, 1023.0);
    ICUNIT_ASSERT_EQUAL(ret, 8.98846567431158e307, 0);

    ret = pow(2.0, -1074.0);
    ICUNIT_ASSERT_EQUAL(ret, 4.9406564584124654e-324, 0);
    return 0;
};
#endif

#if !defined(LOSCFG_ARCH_FPU_DISABLE)
/* @brief Tests testMathPowDomain001. */
LITE_TEST_CASE(PosixMathFuncTestSuite, testMathPowDomain001, Function | MediumTest | Level1)
{
    double ret;

    ret = pow(1.0, INFINITY);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);

    ret = pow(-2.0, INFINITY);
    ICUNIT_ASSERT_EQUAL(ret, INFINITY, 0);

    ret = pow(0.5, INFINITY);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = pow(NAN, 0.0);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);

    ret = pow(-2.0, 3.0);
    ICUNIT_ASSERT_EQUAL(ret, -8.0, 0);

    ret = pow(-2.0, -3.0);
    ICUNIT_ASSERT_EQUAL(ret, -0.125, 0);

    ret = pow(-2.0, 0.5);
    ICUNIT_ASSERT_NOT_EQUAL(ret, ret, 0);

    ret = pow(5e-324, 2.0);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);
    return 0;
};
#endif

#if !defined(LOSCFG_ARCH_FPU_DISABLE)
/* @brief Tests testMathFmodEdge001. */
LITE_TEST_CASE(PosixMathFuncTestSuite, testMathFmodEdge001, Function | MediumTest | Level1)
{
    double ret;

    ret = fmod(1.0, 0.0);
    ICUNIT_ASSERT_NOT_EQUAL(ret, ret, 0);

    ret = fmod(1.0, NAN);
    ICUNIT_ASSERT_NOT_EQUAL(ret, ret, 0);

    ret = fmod(INFINITY, 2.0);
    ICUNIT_ASSERT_NOT_EQUAL(ret, ret, 0);

    ret = fmod(1.0, INFINITY);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);

    ret = fmod(3.0, 3.0);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = fmod(2.0, 5.0);
    ICUNIT_ASSERT_EQUAL(ret, 2.0, 0);

    ret = fmod(5e-324, 2.0);
    ICUNIT_ASSERT_EQUAL(ret, 5e-324, 0);

    ret = fmod(2.0, 5e-324);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);
    return 0;
};
#endif

#if !defined(LOSCFG_ARCH_FPU_DISABLE)
/* @brief Tests testMathLogEdge001. */
LITE_TEST_CASE(PosixMathFuncTestSuite, testMathLogEdge001, Function | MediumTest | Level1)
{
    double ret;

    ret = log(1.0);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = log(1.0 + DBL_EPSILON);
    ICUNIT_ASSERT_EQUAL(ret > 0.0, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret < 1e-15, 1, 0);

    ret = log(1.5);
    ICUNIT_ASSERT_EQUAL(ret > 0.40546, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret < 0.40547, 1, 0);

    ret = log(4.9406564584124654e-324);
    ICUNIT_ASSERT_EQUAL(ret < -744.0, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret > -745.0, 1, 0);
    return 0;
};
#endif

#if !defined(LOSCFG_ARCH_FPU_DISABLE)
/* @brief Tests testMathSqrtSubnormal001. */
LITE_TEST_CASE(PosixMathFuncTestSuite, testMathSqrtSubnormal001, Function | MediumTest | Level1)
{
    double ret;

    ret = sqrt(4.9406564584124654e-324);
    ICUNIT_ASSERT_EQUAL(ret, 0x1p-537, 0);

    ret = sqrt(1e-310);
    ICUNIT_ASSERT_EQUAL(ret > 0.999e-155, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret < 1.001e-155, 1, 0);
    return 0;
};
#endif

#if !defined(LOSCFG_ARCH_FPU_DISABLE)
/* @brief Tests testMathScalbnFrexp001. */
LITE_TEST_CASE(PosixMathFuncTestSuite, testMathScalbnFrexp001, Function | MediumTest | Level1)
{
    double ret;
    int exp = 0;

    ret = scalbn(1.0, 3000);
    ICUNIT_ASSERT_EQUAL(ret, INFINITY, 0);

    ret = scalbn(1.0, -1074);
    ICUNIT_ASSERT_EQUAL(ret, 4.9406564584124654e-324, 0);

    ret = scalbn(2.0, -1080);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = frexp(4.9406564584124654e-324, &exp);
    ICUNIT_ASSERT_EQUAL(ret, 0.5, 0);
    ICUNIT_ASSERT_EQUAL(exp, -1073, exp);

    ret = frexp(8.0, &exp);
    ICUNIT_ASSERT_EQUAL(ret, 0.5, 0);
    ICUNIT_ASSERT_EQUAL(exp, 4, exp);
    return 0;
};
#endif

#if !defined(LOSCFG_ARCH_FPU_DISABLE)
/* @brief Tests testMathRoundHalf001. */
LITE_TEST_CASE(PosixMathFuncTestSuite, testMathRoundHalf001, Function | MediumTest | Level1)
{
    double ret;

    ret = round(-2.5);
    ICUNIT_ASSERT_EQUAL(ret, -3.0, 0);

    ret = round(2.5);
    ICUNIT_ASSERT_EQUAL(ret, 3.0, 0);

    ret = round(-0.5);
    ICUNIT_ASSERT_EQUAL(ret, -1.0, 0);

    ret = round(0.5);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);
    return 0;
};
#endif

void PosixMathFuncTestExt(void)
{
#if !defined(LOSCFG_ARCH_FPU_DISABLE)
    RUN_ONE_TESTCASE_M(testMathPowExtreme001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testMathPowDomain001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testMathFmodEdge001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testMathLogEdge001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testMathSqrtSubnormal001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testMathScalbnFrexp001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testMathRoundHalf001, TEST_FN_LIB_MATH);
#endif
    return;
}
