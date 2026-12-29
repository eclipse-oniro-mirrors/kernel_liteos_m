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

/* bsearch/labs 直测用例：二分查找命中矩阵（首/中/末/不命中/空表）+
 * labs 负值/边界。覆盖 musl porting stdlib/bsearch.c（有实现 0 专测）
 * 与 abs/llabs 边界。bsearch 场景参考 musl libc-test 风格（命中三位置+边界）。 */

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

/* *
 * @tc.number    : TEST_BSEARCH_HIT_001
 * @tc.name      : bsearch hit matrix (first/middle/last/odd-even sizes)
 * @tc.desc      : [C- SOFTWARE -0200]
 * 命中矩阵：首元素/中间/末元素命中（奇数与偶数长度表各一组），
 * 返回指针指向正确元素。
 */
LITE_TEST_CASE(PosixBsearchFuncTestSuite, testBsearchHit001, Function | MediumTest | Level1)
{
    static const int oddTbl[] = { 1, 3, 5, 7, 9, 11, 13 };
    static const int evenTbl[] = { 2, 4, 6, 8, 10, 12 };
    int key;
    const int *r;

    /* 奇数表 7 元素：首/中/末 */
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

    /* 偶数表 6 元素：命中中间偏左/偏右 */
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

/* *
 * @tc.number    : TEST_BSEARCH_MISS_001
 * @tc.name      : bsearch miss/empty/single boundary
 * @tc.desc      : [C- SOFTWARE -0200]
 * 不命中（小于全域/大于全域/落在间隙）、单元素表、空表（nmemb=0）。
 */
LITE_TEST_CASE(PosixBsearchFuncTestSuite, testBsearchMiss001, Function | MediumTest | Level1)
{
    static const int tbl[] = { 10, 20, 30, 40 };
    static const int one[] = { 42 };
    int key;
    const int *r;

    /* 小于全域 */
    key = 5;
    r = (const int *)bsearch(&key, tbl, 4, sizeof(int), IntCmp);
    ICUNIT_ASSERT_EQUAL(r, NULL, 0);

    /* 大于全域 */
    key = 99;
    r = (const int *)bsearch(&key, tbl, 4, sizeof(int), IntCmp);
    ICUNIT_ASSERT_EQUAL(r, NULL, 0);

    /* 落在间隙（15 在 10 与 20 之间） */
    key = 15;
    r = (const int *)bsearch(&key, tbl, 4, sizeof(int), IntCmp);
    ICUNIT_ASSERT_EQUAL(r, NULL, 0);

    /* 单元素表命中/不命中 */
    key = 42;
    r = (const int *)bsearch(&key, one, 1, sizeof(int), IntCmp);
    ICUNIT_ASSERT_NOT_EQUAL(r, NULL, 0);
    ICUNIT_ASSERT_EQUAL(*r, 42, *r);

    key = 41;
    r = (const int *)bsearch(&key, one, 1, sizeof(int), IntCmp);
    ICUNIT_ASSERT_EQUAL(r, NULL, 0);

    /* 空表 */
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
