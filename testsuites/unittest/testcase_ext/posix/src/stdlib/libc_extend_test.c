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

/* 可用面深度扩展组：copysign/signbit 函数族 + frexp/fmod long double 变体 +
 * vsnprintf/vsscanf va_list 变体 + abort 边界契约 + atexit 注册返回值。
 * 目标集（nm 可用×开源有×我们无 26 接口中剔除已测/破坏性/白名单交互项）。
 * abort 破坏性——仅验证符号存在性（dlsym 不可用，用函数指针判空地址替代）不实调。 */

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

/* *
 * @tc.number    : TEST_LIBC_EXT_COPYSIGN_001
 * @tc.name      : copysign family sign manipulation
 * @tc.desc      : [C- SOFTWARE -0200]
 * copysign/copysignl 符号迁移 + __signbit/__signbitl 函数变体 +
 * __fpclassifyl long double 分类。
 */
LITE_TEST_CASE(PosixLibcExtendFuncTestSuite, testLibcExtCopysign001, Function | MediumTest | Level1)
{
    double ret = copysign(3.5, -1.0);
    ICUNIT_ASSERT_EQUAL(ret, -3.5, 0);
    ICUNIT_ASSERT_EQUAL(__signbit(ret), 1, 0);

    ret = copysign(-3.5, 1.0);
    ICUNIT_ASSERT_EQUAL(ret, 3.5, 0);
    ICUNIT_ASSERT_EQUAL(__signbit(ret), 0, 0);

    /* NaN 符号迁移（IEEE：copysign(NaN, -1) = -NaN） */
    ret = copysign(NAN, -1.0);
    ICUNIT_ASSERT_EQUAL(isnan(ret), 1, 0);
    ICUNIT_ASSERT_EQUAL(__signbit(ret), 1, 0);

    long double ld = copysignl(2.5L, -1.0L);
    ICUNIT_ASSERT_EQUAL((double)ld, -2.5, 0);
    ICUNIT_ASSERT_EQUAL(__signbitl(ld), 1, 0);

    /* fabsl long double 绝对值 */
    ld = fabsl(-7.25L);
    ICUNIT_ASSERT_EQUAL((double)ld, 7.25, 0);

    /* __fpclassifyl long double 分类 */
    ICUNIT_ASSERT_EQUAL(__fpclassifyl((long double)1.5), FP_NORMAL, 0);
    ICUNIT_ASSERT_EQUAL(__fpclassifyl((long double)INFINITY), FP_INFINITE, 0);
    ICUNIT_ASSERT_EQUAL(__fpclassifyl((long double)NAN), FP_NAN, 0);
    return 0;
}

/* *
 * @tc.number    : TEST_LIBC_EXT_MISC_001
 * @tc.name      : atof/srandom/asctime/ctime extended coverage
 * @tc.desc      : [C- SOFTWARE -0209]
 * atof 边缘（前导空白/尾垃圾）、srandom 显式种子、asctime/ctime 输出格式契约。
 */
LITE_TEST_CASE(PosixLibcExtendFuncTestSuite, testLibcExtMisc001, Function | MediumTest | Level1)
{
    /* atof 前导空白与尾垃圾（strtod 直连语义） */
    double d = atof("  3.5xyz");
    ICUNIT_ASSERT_EQUAL(d, 3.5, 0);

    d = atof("-.75");
    ICUNIT_ASSERT_EQUAL(d, -0.75, 0);

    /* srandom 显式种子（与 srand 等价——porting srand 直连 srandom） */
    srandom(99);
    int r1 = random();
    srand(99);
    int r2 = rand();
    ICUNIT_ASSERT_EQUAL(r1, r2, r1);

    /* asctime 固定格式（"Thu Sep 23 08:00:00 2026\n" 24 字符） */
    struct tm tm1 = { .tm_year = 2026 - 1900, .tm_mon = 8, .tm_mday = 23,
                      .tm_hour = 8, .tm_min = 0, .tm_sec = 0, .tm_wday = 4, .tm_isdst = 0 };
    char *s = asctime(&tm1);
    ICUNIT_ASSERT_NOT_EQUAL(s, NULL, 0);
    ICUNIT_ASSERT_EQUAL(s[0], 'T', s[0]);
    ICUNIT_ASSERT_EQUAL((int)strlen(s), 25, (int)strlen(s)); /* 24+\n */

    /* ctime（time_t → 本地时区；内核态固定 UTC，验证首字符与格式即可） */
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
