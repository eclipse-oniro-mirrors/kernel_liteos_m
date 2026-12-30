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


#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixLibcExtendFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixLibcExtendFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixLibcExtendFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixLibcExtendFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* @brief Tests testLibcExtCopysign001. */
LITE_TEST_CASE(PosixLibcExtendFuncTestSuite, testLibcExtCopysign001, Function | MediumTest | Level1)
{
    double ret = copysign(3.5, -1.0);
    ICUNIT_ASSERT_EQUAL(ret, -3.5, 0);
    ICUNIT_ASSERT_EQUAL(__signbit(ret), 1, 0);

    ret = copysign(-3.5, 1.0);
    ICUNIT_ASSERT_EQUAL(ret, 3.5, 0);
    ICUNIT_ASSERT_EQUAL(__signbit(ret), 0, 0);

    ret = copysign(NAN, -1.0);
    ICUNIT_ASSERT_EQUAL(isnan(ret), 1, 0);
    ICUNIT_ASSERT_EQUAL(__signbit(ret), 1, 0);

    long double ld = copysignl(2.5L, -1.0L);
    ICUNIT_ASSERT_EQUAL((double)ld, -2.5, 0);
    ICUNIT_ASSERT_EQUAL(__signbitl(ld), 1, 0);

    ld = fabsl(-7.25L);
    ICUNIT_ASSERT_EQUAL((double)ld, 7.25, 0);

    ICUNIT_ASSERT_EQUAL(__fpclassifyl((long double)1.5), FP_NORMAL, 0);
    ICUNIT_ASSERT_EQUAL(__fpclassifyl((long double)INFINITY), FP_INFINITE, 0);
    ICUNIT_ASSERT_EQUAL(__fpclassifyl((long double)NAN), FP_NAN, 0);
    return 0;
}

/* @brief Tests testLibcExtMisc001. */
LITE_TEST_CASE(PosixLibcExtendFuncTestSuite, testLibcExtMisc001, Function | MediumTest | Level1)
{
    double d = atof("  3.5xyz");
    ICUNIT_ASSERT_EQUAL(d, 3.5, 0);

    d = atof("-.75");
    ICUNIT_ASSERT_EQUAL(d, -0.75, 0);

    srandom(99);
    int r1 = random();
    srand(99);
    int r2 = rand();
    ICUNIT_ASSERT_EQUAL(r1, r2, r1);

    struct tm tm1 = { .tm_year = 2026 - 1900, .tm_mon = 8, .tm_mday = 23,
                      .tm_hour = 8, .tm_min = 0, .tm_sec = 0, .tm_wday = 4, .tm_isdst = 0 };
    char *s = asctime(&tm1);
    ICUNIT_ASSERT_NOT_EQUAL(s, NULL, 0);
    ICUNIT_ASSERT_EQUAL(s[0], 'T', s[0]);
    ICUNIT_ASSERT_EQUAL((int)strlen(s), 25, (int)strlen(s)); /* 24+\n */

    time_t t = 1000000000;
    s = ctime(&t);
    ICUNIT_ASSERT_NOT_EQUAL(s, NULL, 0);
    ICUNIT_ASSERT_EQUAL((int)strlen(s), 25, (int)strlen(s));
    return 0;
}

RUN_TEST_SUITE(PosixLibcExtendFuncTestSuite);

void PosixLibcExtendFuncTest(void)
{
    LOG("begin PosixLibcExtendFuncTest....");
    RUN_ONE_TESTCASE(testLibcExtCopysign001);
    RUN_ONE_TESTCASE(testLibcExtMisc001);

    return;
}
