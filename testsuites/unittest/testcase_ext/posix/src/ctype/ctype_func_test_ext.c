/*
 * Extension test cases split from ctype_func_test.c (baseline cases stay in the original file).
 */
/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#include "ohos_types.h"
#include "los_config.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"
/* isalnum_l/isxdigit_l 等 locale 变体声明需要（ctype.h:40-62 段） */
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

/* *
 * @tc.number TEST_CTYPE_ISALNUM_006
 * @tc.name   count isalnum-true characters over the whole ascii table
 * @tc.desc   [C- SOFTWARE -0200]
 * 移植自 musl libc-test/src/functionalext/supplement/ctype/isalnum.c:75-85
 * （isalnum_0400）：枚举 ASCII 0..127，字母数字字符共 62 个
 * （10 数字 + 26 大写 + 26 小写）。
 */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsalnumCount001, Function | MediumTest | Level1)
{
    int total = 0;
    int i;
    /* 全 ASCII 枚举计数：isalnum 为真的字符共 62 个 */
    for (i = 0; i < 128; i++) {
        if (isalnum(i)) {
            total++;
        }
    }
    ICUNIT_ASSERT_EQUAL(total, 62, total);
    return 0;
}

/* *
 * @tc.number TEST_CTYPE_ISSPACE_006
 * @tc.name   count isspace-true characters over the whole ascii table and high bytes
 * @tc.desc   [C- SOFTWARE -0200]
 * 移植自 musl libc-test/src/functionalext/supplement/ctype/isspace.c:113-122
 * （isspace_0900）并扩展高位字节：ASCII 0..127 内空白字符共 6 个
 * （\t \n \v \f \r 与空格）；128..255 高位字节在默认 C locale 下均非空白。
 */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsspaceCount001, Function | MediumTest | Level1)
{
    int total = 0;
    int i;
    /* 全 ASCII 枚举计数：isspace 为真的字符共 6 个 */
    for (i = 0; i < 128; i++) {
        if (isspace(i)) {
            total++;
        }
    }
    ICUNIT_ASSERT_EQUAL(total, 6, total);

    /* 高位字节 128..255：默认 C locale 下均不为空白 */
    int highTotal = 0;
    for (i = 128; i < 256; i++) {
        if (isspace(i)) {
            highTotal++;
        }
    }
    ICUNIT_ASSERT_EQUAL(highTotal, 0, highTotal);
    return 0;
}

/* 用例简要描述: isalnum_l 对字母数字与符号的分类判定 */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsalnumL001, Function | MediumTest | Level1)
{
    int ret;

    /* __isalnum_l 忽略 locale 参数直接转发 isalnum（isalnum.c:8-10），
     * locale_t 传 NULL 安全（函数不解引用），非 0 即真 */
    ret = isalnum_l('A', NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = isalnum_l('1', NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = isalnum_l('+', NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* 用例简要描述: isxdigit_l 对十六进制字符的分类判定 */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsxdigitL001, Function | MediumTest | Level1)
{
    int ret;

    /* __isxdigit_l 同样忽略 locale 参数（isxdigit.c:8-10），locale_t 传 NULL 安全 */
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

/* 用例简要描述: isspace 六类空白字符完整判定 */
LITE_TEST_CASE(PosixCtypeFuncTestSuite, testCtypeIsspaceAll001, Function | MediumTest | Level1)
{
    /* C locale 六类空白：' ' '\t' '\n' '\v' '\f' '\r'（include/ctype.h:26 __isspace） */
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
