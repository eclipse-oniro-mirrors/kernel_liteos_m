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

/* Cases for the locale information interface: nl_langinfo. */

#define _GNU_SOURCE

#include <locale.h>
#include <langinfo.h>
#include <string.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixLocaleFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixLocale, PosixLocaleFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixLocaleFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixLocaleFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* Summary: compares the values nl_langinfo returns for each information item. */
/* @brief Tests testLocaleNlLanginfo001. */
LITE_TEST_CASE(PosixLocaleFuncTestSuite, testLocaleNlLanginfo001, Function | MediumTest | Level1)
{
    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(RADIXCHAR), ".", 0);
    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(THOUSEP), "", 0);

    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(YESEXPR), "^[yY]", 0);
    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(NOEXPR), "^[nN]", 0);
    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(YESSTR), "yes", 0);
    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(NOSTR), "no", 0);

    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(CRNCYSTR), "", 0);

    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(_NL_LOCALE_NAME(LC_CTYPE)), "C", 0);

    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(CODESET), "ASCII", 0);

    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(ABDAY_1), "Sun", 0);
    ICUNIT_ASSERT_STRING_EQUAL(nl_langinfo(AM_STR), "AM", 0);
    return 0;
}

RUN_TEST_SUITE(PosixLocaleFuncTestSuite);

void PosixLocaleFuncTest(void)
{
    LOG("begin PosixLocaleFuncTest....");
    RUN_ONE_TESTCASE_M(testLocaleNlLanginfo001, TEST_FN_LIB_MISC);

    return;
}
