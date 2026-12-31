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

/* libc edge paths: the locale variants of the ctype/string functions and the MB_CUR_MAX internals. */

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <math.h>
#include <time.h>
#include <stdint.h>
#include <stdlib.h>
#include <netdb.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"

#ifdef LOSCFG_SUPPORT_FATFS
#define LIBC_EDGE_ROOT "system"
#endif

#ifdef LOSCFG_SUPPORT_LITTLEFS
#define LIBC_EDGE_ROOT "/littlefs"
#endif

typedef void *libc_locale_t_dummy;
extern int __isalnum_l(int, void *);
extern int __isxdigit_l(int, void *);
extern int __tolower_l(int, void *);
extern int __toupper_l(int, void *);
extern int __strcasecmp_l(const char *, const char *, void *);
extern size_t __ctype_get_mb_cur_max(void);
extern int *__h_errno_location(void);
extern double __math_uflow(uint32_t);

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixLibcEdgeFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixLibcEdgeFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixLibcEdgeFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixLibcEdgeFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* @brief Tests testLibcEdgeLocaleBody001. */
LITE_TEST_CASE(PosixLibcEdgeFuncTestSuite, testLibcEdgeLocaleBody001, Function | MediumTest | Level1)
{
    int ret;
    ret = __isalnum_l('a', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ret = __isalnum_l('8', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ret = __isalnum_l(' ', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = __isxdigit_l('F', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ret = __isxdigit_l('g', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = __tolower_l('A', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 'a', ret);
    ret = __toupper_l('z', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 'Z', ret);
    ret = __tolower_l('5', NULL);
    ICUNIT_ASSERT_EQUAL(ret, '5', ret);

    ret = __strcasecmp_l("AbC", "abc", NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = __strcasecmp_l("abc", "abd", NULL);
    ICUNIT_ASSERT_EQUAL(ret < 0, 1, ret);
    return 0;
}

/* @brief Tests testLibcEdgeHerrno001. */
LITE_TEST_CASE(PosixLibcEdgeFuncTestSuite, testLibcEdgeHerrno001, Function | MediumTest | Level1)
{
    int *loc = __h_errno_location();
    ICUNIT_ASSERT_NOT_EQUAL(loc, NULL, 0);
    *loc = 1;
    ICUNIT_ASSERT_EQUAL(*loc, 1, *loc);
    *loc = 0;
    return 0;
}

/* @brief Tests testLibcEdgePowOverflow001. */
LITE_TEST_CASE(PosixLibcEdgeFuncTestSuite, testLibcEdgePowOverflow001, Function | MediumTest | Level1)
{
    double ret = pow(1e308, 2.0);
    ICUNIT_ASSERT_EQUAL(ret == INFINITY, 1, 0);
    ret = pow(2.0, 1024.0);
    ICUNIT_ASSERT_EQUAL(ret == INFINITY, 1, 0);
    ret = pow(2.0, -1200.0);
    ICUNIT_ASSERT_EQUAL(ret == 0.0, 1, 0);
    return 0;
}

/* @brief Tests testLibcEdgeStrtodHex001. */
LITE_TEST_CASE(PosixLibcEdgeFuncTestSuite, testLibcEdgeStrtodHex001, Function | MediumTest | Level1)
{
    char *end = NULL;
    double ret = strtod("0x1.8p3", &end);
    ICUNIT_ASSERT_EQUAL(ret, 12.0, 0); /* 1.5 * 8 */
    ICUNIT_ASSERT_EQUAL((int)(end - "0x1.8p3"), 7, 0);

    ret = strtod("0X1P-2", &end);
    ICUNIT_ASSERT_EQUAL(ret, 0.25, 0);

    ret = strtod("0x.8p1", &end);
    ICUNIT_ASSERT_EQUAL(ret, 1.0, 0); /* 0.5 * 2 */

    errno = 0;
    ret = strtod("0xg", &end);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);
    ICUNIT_ASSERT_EQUAL((int)(end - "0xg"), 1, 0);
    return 0;
}

RUN_TEST_SUITE(PosixLibcEdgeFuncTestSuite);

void PosixLibcEdgeFuncTest(void)
{
    LOG("begin PosixLibcEdgeFuncTest....");
    RUN_ONE_TESTCASE(testLibcEdgeLocaleBody001);
    RUN_ONE_TESTCASE(testLibcEdgeHerrno001);
    RUN_ONE_TESTCASE(testLibcEdgePowOverflow001);
    RUN_ONE_TESTCASE(testLibcEdgeStrtodHex001);

    return;
}
