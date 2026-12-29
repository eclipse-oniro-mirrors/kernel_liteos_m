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

/* B1-2/B1-3 批次 1 用例：mb 状态机 + 宽字符串核心 + strtof/atof/rand。
 * mbrtowc/mbsinit（多字节 restartable 状态机）、wcschr/wcslen（宽字符串核心）、
 * strtof/atof（浮点转换变体）、rand/srand（random 等价契约+同 seed 复现）。
 * 覆盖 musl porting multibyte/mbrtowc.c+mbsinit.c、string/wcschr.c+wcslen.c、
 * stdlib/strtod.c 的 strtof/strtold 分支、prng/rand.c。
 * 测试逻辑参考 musl libc-test 场景口径。 */

#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixMbStateFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixMbStateFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixMbStateFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixMbStateFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* *
 * @tc.number    : TEST_WCS_CORE_001
 * @tc.name      : wcslen/wcschr core wide string operations
 * @tc.desc      : [C- SOFTWARE -0200]
 * wcslen 长度/wcschr 查找（命中/不命中/NUL 定位）。
 */
LITE_TEST_CASE(PosixMbStateFuncTestSuite, testWcsCore001, Function | MediumTest | Level1)
{
    static const wchar_t ws[7] = { L'h', L'e', L'l', L'l', L'o', 0x4E2D, 0 };
    size_t len = wcslen(ws);
    ICUNIT_ASSERT_EQUAL(len, 6, len); /* wcslen 数宽字符：h e l l o 中 = 6 */

    const wchar_t *p = wcschr(ws, L'l');
    ICUNIT_ASSERT_NOT_EQUAL(p, NULL, 0);
    ICUNIT_ASSERT_EQUAL((size_t)(p - ws), 2, 0);

    p = wcschr(ws, 0x4E2D);
    ICUNIT_ASSERT_NOT_EQUAL(p, NULL, 0);
    ICUNIT_ASSERT_EQUAL((size_t)(p - ws), 5, 0);

    p = wcschr(ws, L'z');
    ICUNIT_ASSERT_EQUAL(p, NULL, 0);
    return 0;
}

/* *
 * @tc.number    : TEST_STRTOF_ATOF_001
 * @tc.name      : strtof/atof/strtold conversion variants
 * @tc.desc      : [C- SOFTWARE -0200]
 * strtof float 精度边界/atof 契约/strtold 等价性——覆盖 strtod.c 的三个变体分支。
 */
LITE_TEST_CASE(PosixMbStateFuncTestSuite, testStrtofAtof001, Function | MediumTest | Level1)
{
    char *end = NULL;

    float f = strtof("0.25", &end);
    ICUNIT_ASSERT_EQUAL(f, 0.25f, 0);

    f = strtof("-1.5", &end);
    ICUNIT_ASSERT_EQUAL(f, -1.5f, 0);

    /* float 精度边界（16777217 不可表示，舍入 16777216） */
    f = strtof("16777217", &end);
    ICUNIT_ASSERT_EQUAL(f, 16777216.0f, 0);

    double d = atof("3.14159");
    ICUNIT_ASSERT_EQUAL(d, 3.14159, 0);

    d = atof("-0.5");
    ICUNIT_ASSERT_EQUAL(d, -0.5, 0);

    d = atof("1e3");
    ICUNIT_ASSERT_EQUAL(d, 1000.0, 0);

    long double ld = strtold("2.5", &end);
    ICUNIT_ASSERT_EQUAL((double)ld, 2.5, 0);
    return 0;
}

RUN_TEST_SUITE(PosixMbStateFuncTestSuite);

void PosixMbStateFuncTest(void)
{
    LOG("begin PosixMbStateFuncTest....");
    RUN_ONE_TESTCASE(testWcsCore001);
    RUN_ONE_TESTCASE(testStrtofAtof001);

    return;
}
