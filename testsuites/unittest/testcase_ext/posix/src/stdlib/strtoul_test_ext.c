/*
 * Extension test cases split from strtoul_test.c (baseline cases stay in the original file).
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
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "ctype.h"
#include "stdlib.h"
#include "string.h"
#include "errno.h"
#include "limits.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is CmsisTaskFuncTestSuite
 */
LITE_TEST_SUIT(Posix, Posixtimer, PosixStdlibStrtoulTest);

/* *
 * @tc.number    : TEST_STDLIB_STRTOUL_011
 * @tc.name      : strtoul accepts negative input by wrapping around without ERANGE
 * @tc.desc      : [C- SOFTWARE -0200]
 * 移植自 musl libc-test/src/functional/strtol.c:45-50：strtoul 对 "-1"/"-2"
 * 按模回绕返回（-1UL/-2UL），不置 ERANGE（errno 保持 0），endptr 停在数字串尾。
 */
LITE_TEST_CASE(PosixStdlibStrtoulTest, testStdlibStrtoulNeg001, Function | MediumTest | Level1)
{
    char nPtr[] = "-1";
    char *endPtr = NULL;
    unsigned long ret;

    /* "-1" 模回绕为 ULONG_MAX，负数本身不触发 ERANGE */
    errno = 0;
    ret = strtoul(nPtr, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, ULONG_MAX, ret);
    ICUNIT_ASSERT_EQUAL(errno, 0, errno);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtr, 2, (int)(endPtr - nPtr));

    /* "-2" 模回绕为 ULONG_MAX-1，同样不置 ERANGE */
    char nPtr2[] = "-2";
    errno = 0;
    ret = strtoul(nPtr2, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, ULONG_MAX - 1, ret);
    ICUNIT_ASSERT_EQUAL(errno, 0, errno);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtr2, 2, (int)(endPtr - nPtr2));
    return 0;
}

/* *
 * @tc.number    : TEST_STDLIB_STRTOUL_012
 * @tc.name      : strtoul overflow is clamped to ULONG_MAX and sets ERANGE
 * @tc.desc      : [C- SOFTWARE -0200]
 * 移植自 musl libc-test/src/functional/strtol.c:42-44（32 位正溢出）与
 * :57-59（32 位负溢出）、:67-69/:82-84（64 位对应值）：超出 unsigned long
 * 表示范围时 clamp 到 ULONG_MAX、errno 置 ERANGE、endptr 停在数字串尾。
 */
LITE_TEST_CASE(PosixStdlibStrtoulTest, testStdlibStrtoulOverflow001, Function | MediumTest | Level1)
{
    char *endPtr = NULL;
    unsigned long ret;

    if (sizeof(unsigned long) == 4) {
        /* 32 位：正向 4294967296 溢出 clamp 到 ULONG_MAX 并置 ERANGE */
        char nPtrPos[] = "4294967296";
        errno = 0;
        ret = strtoul(nPtrPos, &endPtr, 10);
        ICUNIT_ASSERT_EQUAL(ret, ULONG_MAX, ret);
        ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
        ICUNIT_ASSERT_EQUAL(endPtr - nPtrPos, 10, (int)(endPtr - nPtrPos));

        /* 32 位：负向 -4294967296 溢出 clamp 到 ULONG_MAX 并置 ERANGE */
        char nPtrNeg[] = "-4294967296";
        errno = 0;
        ret = strtoul(nPtrNeg, &endPtr, 10);
        ICUNIT_ASSERT_EQUAL(ret, ULONG_MAX, ret);
        ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
        ICUNIT_ASSERT_EQUAL(endPtr - nPtrNeg, 11, (int)(endPtr - nPtrNeg));
    } else {
        /* 64 位：对应 musl :67-69/:82-84 的 64 位边界值 */
        char nPtrPos[] = "18446744073709551616";
        errno = 0;
        ret = strtoul(nPtrPos, &endPtr, 10);
        ICUNIT_ASSERT_EQUAL(ret, ULONG_MAX, ret);
        ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
        ICUNIT_ASSERT_EQUAL(endPtr - nPtrPos, 20, (int)(endPtr - nPtrPos));

        char nPtrNeg[] = "-18446744073709551616";
        errno = 0;
        ret = strtoul(nPtrNeg, &endPtr, 10);
        ICUNIT_ASSERT_EQUAL(ret, ULONG_MAX, ret);
        ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
        ICUNIT_ASSERT_EQUAL(endPtr - nPtrNeg, 21, (int)(endPtr - nPtrNeg));
    }
    return 0;
}

void PosixStdlibStrtoulFuncTestExt(void)
{
    RUN_ONE_TESTCASE_M(testStdlibStrtoulNeg001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibStrtoulOverflow001, TEST_FN_LIB_MISC);
    return;
}
