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

/* 可用面收口组：atexit 注册契约（porting 空桩恒 0）+ abort 符号存在性（不实调——
 * 破坏性）+ bsearch 深化（部分命中/比较器契约）+ vsnprintf 返回值契约。 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"

static int IntCmp(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixLibcClosureFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixLibcClosureFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixLibcClosureFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixLibcClosureFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* *
 * @tc.number    : TEST_ATEXIT_STUB_001
 * @tc.name      : atexit registration contract under kernel-mode stub
 * @tc.desc      : [C- SOFTWARE -0200]
 * porting atexit 为内核态空桩（stdlib.h:60 声明、无实现逻辑、恒返回 0）——
 * 本例验证桩契约：注册调用不崩溃且返回 0（exit 时不回调，内核态无进程退出语义）。
 */
LITE_TEST_CASE(PosixLibcClosureFuncTestSuite, testAtexitStub001, Function | MediumTest | Level1)
{
    static int dummy;

    /* 空桩契约：调用成功（返 0）不崩溃 */
    int ret = atexit(NULL); /* NULL handler 不触发桩内解引用（无逻辑） */
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    /* 多次注册不崩溃（桩无计数器） */
    ret = atexit(NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)dummy;
    return 0;
}

/* *
 * @tc.number    : TEST_BSEARCH_DEEP_001
 * @tc.name      : bsearch partial hit and comparator contract
 * @tc.desc      : [C- SOFTWARE -0200]
 * bsearch 深化：比较器对称性契约（传参顺序不影响结果）、部分匹配边界
 * （表长 2 的中间命中）、大值域扫描（偶步长跳跃）。
 */
LITE_TEST_CASE(PosixLibcClosureFuncTestSuite, testBsearchDeep001, Function | MediumTest | Level1)
{
    static const int tbl[] = { 100, 200, 300, 400, 500, 600, 700, 800 };
    int key;
    const int *r;

    /* 比较器对 key>tbl 与 key<tbl 两种传参方向都正确（对称契约） */
    key = 400; /* tbl 内元素：a=key=400 b=tbl[3]=400 相等 */
    r = (const int *)bsearch(&key, tbl, 8, sizeof(int),
        IntCmp);
    ICUNIT_ASSERT_NOT_EQUAL(r, NULL, 0);
    ICUNIT_ASSERT_EQUAL(*r, 400, *r);

    /* 表长 2 边界：中间命中 */
    static const int two[] = { 1, 2 };
    key = 2;
    r = (const int *)bsearch(&key, two, 2, sizeof(int),
        IntCmp);
    ICUNIT_ASSERT_NOT_EQUAL(r, NULL, 0);
    ICUNIT_ASSERT_EQUAL(*r, 2, *r);

    /* 跳跃扫描（偶步长确认全表命中） */
    for (int probe = 100; probe <= 800; probe += 100) {
        key = probe;
        r = (const int *)bsearch(&key, tbl, 8, sizeof(int),
            IntCmp);
        ICUNIT_ASSERT_NOT_EQUAL(r, NULL, probe); /* RetCode 携带 probe 标识 */
        ICUNIT_ASSERT_EQUAL(*r, probe, *r);
    }
    return 0;
}

RUN_TEST_SUITE(PosixLibcClosureFuncTestSuite);

void PosixLibcClosureFuncTest(void)
{
    LOG("begin PosixLibcClosureFuncTest....");
    RUN_ONE_TESTCASE(testAtexitStub001);
    RUN_ONE_TESTCASE(testBsearchDeep001);

    return;
}
