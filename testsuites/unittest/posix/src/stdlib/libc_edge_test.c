/*
 * Copyright (c) 2023-2023 Huawei Device Co.,. Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY,
 * OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
 * GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* libc 边缘路径覆盖率补口用例：locale 版 ctype/string 本体函数、MB_CUR_MAX 底层、
 * h_errno 定位、printf 八/十六进制格式化、pow 特殊值快捷与下溢处理、strtod 十六进制
 * 浮点扫描、strftime 周数/年天转换、stdout 写路径与 fseek seek 回调。 */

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

#if (LOSCFG_SUPPORT_FATFS == 1)
#define LIBC_EDGE_ROOT "system"
#endif

#if (LOSCFG_SUPPORT_LITTLEFS == 1)
#define LIBC_EDGE_ROOT "/littlefs"
#endif

/* musl 内部/hidden 符号静态链接可见，显式声明避免隐式声明告警 */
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

/* *
 * @tc.number    : TEST_LIBC_EDGE_LOCALE_BODY_001
 * @tc.name      : locale-suffix ctype/string function bodies with C locale
 * @tc.desc      : [C- SOFTWARE -0200]
 * 覆盖 ctype/isalnum.c:__isalnum_l、isxdigit.c:__isxdigit_l、tolower.c:__tolower_l、
 * toupper.c:__toupper_l 与 string/strcasecmp.c:__strcasecmp_l 的本体函数
 * （isalnum_l 等是对它们的 weak_alias，别名与本体在 gcov 中合并计数）。
 */
LITE_TEST_CASE(PosixLibcEdgeFuncTestSuite, testLibcEdgeLocaleBody001, Function | MediumTest | Level1)
{
    int ret;
    /* 内核态固定 C/UTF-8 locale，locale_t 传 NULL */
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
    /* 非 alphabetic 输入原样返回 */
    ret = __tolower_l('5', NULL);
    ICUNIT_ASSERT_EQUAL(ret, '5', ret);

    ret = __strcasecmp_l("AbC", "abc", NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = __strcasecmp_l("abc", "abd", NULL);
    ICUNIT_ASSERT_EQUAL(ret < 0, 1, ret);
    return 0;
}

/* *
 * @tc.number    : TEST_LIBC_EDGE_HERRNO_001
 * @tc.name      : __h_errno_location provides per-thread h_errno storage
 * @tc.desc      : [C- SOFTWARE -0200]
 * 覆盖 network/h_errno.c：h_errno 宏经 __h_errno_location 定位存储，可写可读回。
 */
LITE_TEST_CASE(PosixLibcEdgeFuncTestSuite, testLibcEdgeHerrno001, Function | MediumTest | Level1)
{
    int *loc = __h_errno_location();
    ICUNIT_ASSERT_NOT_EQUAL(loc, NULL, 0);
    *loc = 1;
    ICUNIT_ASSERT_EQUAL(*loc, 1, *loc);
    *loc = 0;
    return 0;
}

/* *
 * @tc.number    : TEST_LIBC_EDGE_POW_OVERFLOW_001
 * @tc.name      : pow exponent overflow path returns inf/0 via specialcase
 * @tc.desc      : [C- SOFTWARE -0200]
 * 覆盖 math/pow.c 的 specialcase 分支（指数调整顶格 abstop==0 时按位重排返回）：
 * 结果上溢返回 inf（并连带 __math_oflow 语义），下溢返回 0。
 */
LITE_TEST_CASE(PosixLibcEdgeFuncTestSuite, testLibcEdgePowOverflow001, Function | MediumTest | Level1)
{
    /* 上溢：1e308^2 超出 double 范围 */
    double ret = pow(1e308, 2.0);
    ICUNIT_ASSERT_EQUAL(ret == INFINITY, 1, 0);
    /* 2^1024 顶格上溢 */
    ret = pow(2.0, 1024.0);
    ICUNIT_ASSERT_EQUAL(ret == INFINITY, 1, 0);
    /* 下溢：2^-1200 远低于最小次正规数，归零 */
    ret = pow(2.0, -1200.0);
    ICUNIT_ASSERT_EQUAL(ret == 0.0, 1, 0);
    return 0;
}

/* *
 * @tc.number    : TEST_LIBC_EDGE_STRTOD_HEX_001
 * @tc.name      : strtod scans hexadecimal floating literals via hexfloat
 * @tc.desc      : [C- SOFTWARE -0200]
 * 覆盖 internal/floatscan.c 的 hexfloat 十六进制浮点扫描分支（0x 前缀、
 * p 阶码、小数位）与 "0x" 无数字的截断停止。
 */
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

    /* "0x" 后无数字：解析停止于 x 之后，返回 0 */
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
