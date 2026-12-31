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

/*
 */

#include "ohos_types.h"
#include "los_config.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"
#define _POSIX_SOURCE
#include <ctype.h>

#define RET_TRUE 1
#define RET_FALSE 0

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is CmsisTaskFuncTestSuite
 */
LITE_TEST_SUIT(Posix, Posixctype, PosixCtypeFuncTestSuite);

/* @brief Tests testCtypeIsalnumCount001. */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsalnumCount001, Function | MediumTest | Level1)
{
    int total = 0;
    int i;
    for (i = 0; i < 128; i++) {
        if (isalnum(i)) {
            total++;
        }
    }
    ICUNIT_ASSERT_EQUAL(total, 62, total);
    return 0;
}

/* @brief Tests testCtypeIsspaceCount001. */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsspaceCount001, Function | MediumTest | Level1)
{
    int total = 0;
    int i;
    for (i = 0; i < 128; i++) {
        if (isspace(i)) {
            total++;
        }
    }
    ICUNIT_ASSERT_EQUAL(total, 6, total);

    int highTotal = 0;
    for (i = 128; i < 256; i++) {
        if (isspace(i)) {
            highTotal++;
        }
    }
    ICUNIT_ASSERT_EQUAL(highTotal, 0, highTotal);
    return 0;
}

/* @brief Tests testCtypeIsalnumL001. */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsalnumL001, Function | MediumTest | Level1)
{
    int ret;

    ret = isalnum_l('A', NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = isalnum_l('1', NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = isalnum_l('+', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* @brief Tests testCtypeIsxdigitL001. */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsxdigitL001, Function | MediumTest | Level1)
{
    int ret;

    ret = isxdigit_l('5', NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = isxdigit_l('a', NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = isxdigit_l('F', NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = isxdigit_l('g', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = isxdigit_l('z', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* @brief Tests testCtypeIsspaceAll001. */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsspaceAll001, Function | MediumTest | Level1)
{
    static const int spaceChars[] = {' ', '\t', '\n', '\v', '\f', '\r'};
    size_t i;
    int ret;

    for (i = 0; i < sizeof(spaceChars) / sizeof(spaceChars[0]); i++) {
        ret = isspace(spaceChars[i]);
        ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);
    }

    ret = isspace('a');
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

void PosixCtypeFuncTestExt(void)
{
    RUN_ONE_TESTCASE_M(testCtypeIsalnumCount001, TEST_FN_LIB_STRING);
    RUN_ONE_TESTCASE_M(testCtypeIsspaceCount001, TEST_FN_LIB_STRING);
    RUN_ONE_TESTCASE_M(testCtypeIsalnumL001, TEST_FN_LIB_STRING);
    RUN_ONE_TESTCASE_M(testCtypeIsxdigitL001, TEST_FN_LIB_STRING);
    RUN_ONE_TESTCASE_M(testCtypeIsspaceAll001, TEST_FN_LIB_STRING);
    return;
}
