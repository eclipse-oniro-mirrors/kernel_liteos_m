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

#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "ctype.h"
#include "stdlib.h"
#include "string.h"
#include "errno.h"
#include "limits.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is CmsisTaskFuncTestSuite
 */
LITE_TEST_SUIT(Posix, Posixtimer, PosixStdlibStrtolTest);

/* @brief Tests testStdlibStrtolOverflow001. */
LITE_TEST_CASE(PosixStdlibStrtolTest, testStdlibStrtolOverflow001, Function | MediumTest | Level1)
{
    char *endPtr = NULL;
    long ret;

    if (sizeof(long) == 4) {
        char nPtrPos[] = "2147483648";
        errno = 0;
        ret = strtol(nPtrPos, &endPtr, 10);
        ICUNIT_ASSERT_EQUAL(ret, LONG_MAX, ret);
        ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
        ICUNIT_ASSERT_EQUAL(endPtr - nPtrPos, 10, (int)(endPtr - nPtrPos));

        char nPtrNeg[] = "-2147483649";
        errno = 0;
        ret = strtol(nPtrNeg, &endPtr, 10);
        ICUNIT_ASSERT_EQUAL(ret, LONG_MIN, ret);
        ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
        ICUNIT_ASSERT_EQUAL(endPtr - nPtrNeg, 11, (int)(endPtr - nPtrNeg));
    } else {
        char nPtrPos[] = "9223372036854775808";
        errno = 0;
        ret = strtol(nPtrPos, &endPtr, 10);
        ICUNIT_ASSERT_EQUAL(ret, LONG_MAX, ret);
        ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
        ICUNIT_ASSERT_EQUAL(endPtr - nPtrPos, 19, (int)(endPtr - nPtrPos));

        char nPtrNeg[] = "-9223372036854775809";
        errno = 0;
        ret = strtol(nPtrNeg, &endPtr, 10);
        ICUNIT_ASSERT_EQUAL(ret, LONG_MIN, ret);
        ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
        ICUNIT_ASSERT_EQUAL(endPtr - nPtrNeg, 20, (int)(endPtr - nPtrNeg));
    }
    return 0;
}

/* @brief Tests testStdlibStrtolBase001. */
LITE_TEST_CASE(PosixStdlibStrtolTest, testStdlibStrtolBase001, Function | MediumTest | Level1)
{
    char nPtr[] = "0xz";
    char *endPtr = NULL;
    long ret;

    ret = strtol("z", NULL, 36);
    ICUNIT_ASSERT_EQUAL(ret, 35, ret);

    ret = strtol("00010010001101000101011001111000", NULL, 2);
    ICUNIT_ASSERT_EQUAL(ret, 0x12345678, ret);

    ret = strtol(nPtr, &endPtr, 16);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtr, 1, (int)(endPtr - nPtr));

    char nPtr37[] = "123";
    errno = 0;
    ret = strtol(nPtr37, &endPtr, 37);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtr37, 0, (int)(endPtr - nPtr37));
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    return 0;
}

/* @brief Tests testStdlibStrtolWs001. */
LITE_TEST_CASE(PosixStdlibStrtolTest, testStdlibStrtolWs001, Function | MediumTest | Level1)
{
    char nPtr[] = "  015437";
    char *endPtr = NULL;
    long ret;

    ret = strtol(nPtr, &endPtr, 8);
    ICUNIT_ASSERT_EQUAL(ret, 015437, ret);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtr, 8, (int)(endPtr - nPtr));

    char nPtrPlus[] = "+";
    ret = strtol(nPtrPlus, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtrPlus, 0, (int)(endPtr - nPtrPlus));

    char nPtrMinus[] = "-";
    ret = strtol(nPtrMinus, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtrMinus, 0, (int)(endPtr - nPtrMinus));

    char nPtrEmpty[] = "";
    ret = strtol(nPtrEmpty, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtrEmpty, 0, (int)(endPtr - nPtrEmpty));
    return 0;
}

/* @brief Tests testStdlibStrtoll001. */
LITE_TEST_CASE(PosixStdlibStrtolTest, testStdlibStrtoll001, Function | MediumTest | Level1)
{
    char nPtr[] = "  -675x";
    char *endPtr = NULL;
    long long ret;

    ret = strtoll(nPtr, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, -675LL, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtr), 6, (int)(endPtr - nPtr));

    char nPtrPlus[] = "+123";
    ret = strtoll(nPtrPlus, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, 123LL, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtrPlus), 4, (int)(endPtr - nPtrPlus));

    char nPtrEmpty[] = "";
    ret = strtoll(nPtrEmpty, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, 0LL, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtrEmpty), 0, (int)(endPtr - nPtrEmpty));

    char nPtrMinus[] = "-";
    ret = strtoll(nPtrMinus, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, 0LL, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtrMinus), 0, (int)(endPtr - nPtrMinus));
    return 0;
}

/* @brief Tests testStdlibStrtollBase001. */
LITE_TEST_CASE(PosixStdlibStrtolTest, testStdlibStrtollBase001, Function | MediumTest | Level1)
{
    char nPtr[] = "0xz";
    char *endPtr = NULL;
    long long ret;

    ret = strtoll("z", NULL, 36);
    ICUNIT_ASSERT_EQUAL(ret, 35LL, (int)ret);

    ret = strtoll("0x10", NULL, 0);
    ICUNIT_ASSERT_EQUAL(ret, 16LL, (int)ret);

    ret = strtoll("010", NULL, 0);
    ICUNIT_ASSERT_EQUAL(ret, 8LL, (int)ret);

    ret = strtoll(nPtr, &endPtr, 16);
    ICUNIT_ASSERT_EQUAL(ret, 0LL, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtr), 1, (int)(endPtr - nPtr));

    char nPtr37[] = "123";
    errno = 0;
    ret = strtoll(nPtr37, &endPtr, 37);
    ICUNIT_ASSERT_EQUAL(ret, 0LL, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtr37), 0, (int)(endPtr - nPtr37));
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    ret = strtoll(nPtr37, &endPtr, 1);
    ICUNIT_ASSERT_EQUAL(ret, 0LL, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtr37), 0, (int)(endPtr - nPtr37));
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    return 0;
}

/* @brief Tests testStdlibStrtollOverflow001. */
LITE_TEST_CASE(PosixStdlibStrtolTest, testStdlibStrtollOverflow001, Function | MediumTest | Level1)
{
    char *endPtr = NULL;
    long long ret;

    char nPtrPos[] = "9223372036854775808";
    errno = 0;
    ret = strtoll(nPtrPos, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, LLONG_MAX, (int)ret);
    ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtrPos), 19, (int)(endPtr - nPtrPos));

    char nPtrNeg[] = "-9223372036854775809";
    errno = 0;
    ret = strtoll(nPtrNeg, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, LLONG_MIN, (int)ret);
    ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtrNeg), 20, (int)(endPtr - nPtrNeg));

    errno = 0;
    ret = strtoll("9223372036854775807", &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, LLONG_MAX, (int)ret);
    ICUNIT_ASSERT_EQUAL(errno, 0, errno);

    errno = 0;
    ret = strtoll("-9223372036854775808", &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, LLONG_MIN, (int)ret);
    ICUNIT_ASSERT_EQUAL(errno, 0, errno);

    char nPtrLong[] = "99999999999999999999999999";
    errno = 0;
    ret = strtoll(nPtrLong, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, LLONG_MAX, (int)ret);
    ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
    ICUNIT_ASSERT_EQUAL((int)(endPtr - nPtrLong), 26, (int)(endPtr - nPtrLong));
    return 0;
}

void PosixStdlibStrtolFuncTestExt(void)
{
    RUN_ONE_TESTCASE_M(testStdlibStrtolOverflow001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibStrtolBase001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibStrtolWs001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibStrtoll001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibStrtollBase001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibStrtollOverflow001, TEST_FN_LIB_MISC);
    return;
}
