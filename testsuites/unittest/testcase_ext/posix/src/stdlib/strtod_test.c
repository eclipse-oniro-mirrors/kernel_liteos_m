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

/* Cases for the numeric string parsing interfaces: strtod, strtoull, strtoul, sscanf. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <float.h>
#include <math.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixStdlibStrtodTest
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixStdlibStrtodTest);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdlibStrtodTestSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdlibStrtodTestTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* Summary: strtod parsing of hexadecimal floating strings and the overflow fallback. */
/* @brief Tests testStdlibStrtodHex001. */
LITE_TEST_CASE(PosixStdlibStrtodTest, testStdlibStrtodHex001, Function | MediumTest | Level1)
{
    const char *src = "0x1p3";
    char *end = NULL;
    double ret;

    ret = strtod(src, &end);
    ICUNIT_ASSERT_EQUAL(ret, 8.0, 0);
    ICUNIT_ASSERT_EQUAL((int)(end - src), 5, (int)(end - src));

    ret = strtod("0x1.8p1", &end);
    ICUNIT_ASSERT_EQUAL(ret, 3.0, 0);

    ret = strtod("0x1p-3", &end);
    ICUNIT_ASSERT_EQUAL(ret, 0.125, 0);

    errno = 0;
    ret = strtod("0x1p1024", &end);
    ICUNIT_ASSERT_EQUAL(ret, HUGE_VAL, 0);

    errno = 0;
    ret = strtod("0x1p1103", &end);
    ICUNIT_ASSERT_EQUAL(ret, HUGE_VAL, 0);
    ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);

    errno = 0;
    ret = strtod("0xg", &end);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);
    ICUNIT_ASSERT_EQUAL(*end, 'x', *end);
    return 0;
}

/* @brief Tests testStdlibStrtodLiteral001. */
LITE_TEST_CASE(PosixStdlibStrtodTest, testStdlibStrtodLiteral001, Function | MediumTest | Level1)
{
    const char *srcInfo = "info";
    const char *srcIn = "in";
    char *end = NULL;
    double ret;

    ret = strtod("inf", &end);
    ICUNIT_ASSERT_EQUAL(ret, HUGE_VAL, 0);

    ret = strtod("-infinity", &end);
    ICUNIT_ASSERT_EQUAL(ret, -HUGE_VAL, 0);

    ret = strtod("nan", &end);
    ICUNIT_ASSERT_NOT_EQUAL(ret, ret, 0);

    ret = strtod("nan(abc)", &end);
    ICUNIT_ASSERT_NOT_EQUAL(ret, ret, 0);

    ret = strtod(srcInfo, &end);
    ICUNIT_ASSERT_EQUAL(ret, HUGE_VAL, 0);
    ICUNIT_ASSERT_EQUAL(*end, 'o', *end);

    errno = 0;
    ret = strtod(srcIn, &end);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    ICUNIT_ASSERT_EQUAL(end == srcIn, 1, 0);
    return 0;
}

/* @brief Tests testStdlibStrtodForm001. */
LITE_TEST_CASE(PosixStdlibStrtodTest, testStdlibStrtodForm001, Function | MediumTest | Level1)
{
    const char *src = ".5";
    char *end = NULL;
    double ret;

    ret = strtod(src, &end);
    ICUNIT_ASSERT_EQUAL(ret, 0.5, 0);
    ICUNIT_ASSERT_EQUAL((int)(end - src), 2, (int)(end - src));

    ret = strtod("5.", &end);
    ICUNIT_ASSERT_EQUAL(ret, 5.0, 0);
    ICUNIT_ASSERT_EQUAL((int)(end - "5."), 2, (int)(end - "5."));

    ret = strtod("1e", &end);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);
    ICUNIT_ASSERT_EQUAL(*end, 'e', *end);

    ret = strtod("1e+", &end);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);
    ICUNIT_ASSERT_EQUAL(*end, 'e', *end);

    ret = strtod("1e-320", &end);
    ICUNIT_ASSERT_EQUAL(ret > 0.0, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret < DBL_MIN, 1, 0);

    ret = strtod("1.00000000000000000000000012345", &end);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0);

    errno = 0;
    ret = strtod("1e9999", &end);
    ICUNIT_ASSERT_EQUAL(ret, HUGE_VAL, 0);
    ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
    return 0;
}

/* @brief Tests testStdlibStrtoullRange001. */
LITE_TEST_CASE(PosixStdlibStrtodTest, testStdlibStrtoullRange001, Function | MediumTest | Level1)
{
    unsigned long long ret;

    errno = 0;
    ret = strtoull("18446744073709551615", NULL, 10);
    ICUNIT_ASSERT_EQUAL(ret, 18446744073709551615ULL, 0);
    ICUNIT_ASSERT_NOT_EQUAL(errno, ERANGE, errno);

    errno = 0;
    ret = strtoull("18446744073709551616", NULL, 10);
    ICUNIT_ASSERT_EQUAL(ret, 18446744073709551615ULL, 0);
    ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);

    errno = 0;
    ret = strtoull("99999999999999999999", NULL, 10);
    ICUNIT_ASSERT_EQUAL(ret, 18446744073709551615ULL, 0);
    ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);

    errno = 0;
    ret = strtoull("4294967296", NULL, 10);
    ICUNIT_ASSERT_EQUAL(ret, 4294967296ULL, 0);
    ICUNIT_ASSERT_NOT_EQUAL(errno, ERANGE, errno);

#if (ULONG_MAX <= 0xffffffffUL)
    unsigned long retUlong;
    errno = 0;
    retUlong = strtoul("4294967296", NULL, 10);
    ICUNIT_ASSERT_EQUAL(retUlong, 0xffffffffUL, 0);
    ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
#endif
    return 0;
}

/* @brief Tests testStdlibSscanfInt001. */
LITE_TEST_CASE(PosixStdlibStrtodTest, testStdlibSscanfInt001, Function | MediumTest | Level1)
{
    int value = 0;
    int ret;

    ret = sscanf("12345", "%3d", &value);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_EQUAL(value, 123, value);

    ret = sscanf("  42", "%d", &value);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_EQUAL(value, 42, value);

    value = 42;
    ret = sscanf("0x", "%x", &value);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(value, 42, value);

    value = 42;
    ret = sscanf("0xg", "%x", &value);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(value, 42, value);

    ret = sscanf("123 456", "%*d %d", &value);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_EQUAL(value, 456, value);
    return 0;
}

RUN_TEST_SUITE(PosixStdlibStrtodTest);

void PosixStdlibStrtodFuncTest(void)
{
    LOG("begin PosixStdlibStrtodFuncTest....");
    RUN_ONE_TESTCASE_M(testStdlibStrtodHex001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibStrtodLiteral001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibStrtodForm001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibStrtoullRange001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibSscanfInt001, TEST_FN_LIB_STDIO);

    return;
}
