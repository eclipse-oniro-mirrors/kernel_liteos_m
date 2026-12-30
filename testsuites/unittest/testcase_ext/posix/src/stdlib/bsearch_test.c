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


#include <stdlib.h>
#include <string.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixBsearchFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixBsearchFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixBsearchFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixBsearchFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

static int IntCmp(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

/* @brief Tests testBsearchHit001. */
LITE_TEST_CASE(PosixBsearchFuncTestSuite, testBsearchHit001, Function | MediumTest | Level1)
{
    static const int oddTbl[] = { 1, 3, 5, 7, 9, 11, 13 };
    static const int evenTbl[] = { 2, 4, 6, 8, 10, 12 };
    int key;
    const int *r;

    key = 1;
    r = (const int *)bsearch(&key, oddTbl, 7, sizeof(int), IntCmp);
    ICUNIT_ASSERT_NOT_EQUAL(r, NULL, 0);
    ICUNIT_ASSERT_EQUAL(*r, 1, *r);

    key = 7;
    r = (const int *)bsearch(&key, oddTbl, 7, sizeof(int), IntCmp);
    ICUNIT_ASSERT_NOT_EQUAL(r, NULL, 0);
    ICUNIT_ASSERT_EQUAL(*r, 7, *r);

    key = 13;
    r = (const int *)bsearch(&key, oddTbl, 7, sizeof(int), IntCmp);
    ICUNIT_ASSERT_NOT_EQUAL(r, NULL, 0);
    ICUNIT_ASSERT_EQUAL(*r, 13, *r);

    key = 6;
    r = (const int *)bsearch(&key, evenTbl, 6, sizeof(int), IntCmp);
    ICUNIT_ASSERT_NOT_EQUAL(r, NULL, 0);
    ICUNIT_ASSERT_EQUAL(*r, 6, *r);

    key = 8;
    r = (const int *)bsearch(&key, evenTbl, 6, sizeof(int), IntCmp);
    ICUNIT_ASSERT_NOT_EQUAL(r, NULL, 0);
    ICUNIT_ASSERT_EQUAL(*r, 8, *r);
    return 0;
}

/* @brief Tests testBsearchMiss001. */
LITE_TEST_CASE(PosixBsearchFuncTestSuite, testBsearchMiss001, Function | MediumTest | Level1)
{
    static const int tbl[] = { 10, 20, 30, 40 };
    static const int one[] = { 42 };
    int key;
    const int *r;

    key = 5;
    r = (const int *)bsearch(&key, tbl, 4, sizeof(int), IntCmp);
    ICUNIT_ASSERT_EQUAL(r, NULL, 0);

    key = 99;
    r = (const int *)bsearch(&key, tbl, 4, sizeof(int), IntCmp);
    ICUNIT_ASSERT_EQUAL(r, NULL, 0);

    key = 15;
    r = (const int *)bsearch(&key, tbl, 4, sizeof(int), IntCmp);
    ICUNIT_ASSERT_EQUAL(r, NULL, 0);

    key = 42;
    r = (const int *)bsearch(&key, one, 1, sizeof(int), IntCmp);
    ICUNIT_ASSERT_NOT_EQUAL(r, NULL, 0);
    ICUNIT_ASSERT_EQUAL(*r, 42, *r);

    key = 41;
    r = (const int *)bsearch(&key, one, 1, sizeof(int), IntCmp);
    ICUNIT_ASSERT_EQUAL(r, NULL, 0);

    key = 1;
    r = (const int *)bsearch(&key, tbl, 0, sizeof(int), IntCmp);
    ICUNIT_ASSERT_EQUAL(r, NULL, 0);
    return 0;
}

RUN_TEST_SUITE(PosixBsearchFuncTestSuite);

void PosixBsearchFuncTest(void)
{
    LOG("begin PosixBsearchFuncTest....");
    RUN_ONE_TESTCASE(testBsearchHit001);
    RUN_ONE_TESTCASE(testBsearchMiss001);

    return;
}
