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

/*
 * Extension test cases split from strtoull_test.c (baseline cases stay in the original file).
 */

#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "ctype.h"
#include "errno.h"
#include "limits.h"
#include "stdlib.h"
#include "string.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is CmsisTaskFuncTestSuite
 */
LITE_TEST_SUIT(Posix, Posixtimer, PosixStdlibStrtoullTest);

/* *
 * @tc.number    : TEST_STDLIB_STRTOULL_011
 * @tc.name      : strtoull accepts negative input by wrapping, negative overflow sets ERANGE
 * @tc.desc      : [C- SOFTWARE -0200]
 * 移植自 musl libc-test/src/functional/strtol.c:99-104 与 :111-113："-1" 按模
 * 回绕返回 ULLONG_MAX 且不置 ERANGE（errno 保持 0）；"-18446744073709551616"
 * 负向溢出 clamp 到 ULLONG_MAX 并置 ERANGE，endptr 均停在数字串尾。
 */
LITE_TEST_CASE(PosixStdlibStrtoullTest, testStdlibStrtoullNeg001, Function | MediumTest | Level1)
{
    char nPtr[] = "-1";
    char *endPtr = NULL;
    unsigned long long ret;

    /* "-1" 模回绕为 ULLONG_MAX，负数本身不触发 ERANGE */
    errno = 0;
    ret = strtoull(nPtr, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, ULLONG_MAX, ret);
    ICUNIT_ASSERT_EQUAL(errno, 0, errno);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtr, 2, (int)(endPtr - nPtr));

    /* 负向溢出 -18446744073709551616 clamp 到 ULLONG_MAX 并置 ERANGE */
    char nPtrNeg[] = "-18446744073709551616";
    errno = 0;
    ret = strtoull(nPtrNeg, &endPtr, 10);
    ICUNIT_ASSERT_EQUAL(ret, ULLONG_MAX, ret);
    ICUNIT_ASSERT_EQUAL(errno, ERANGE, errno);
    ICUNIT_ASSERT_EQUAL(endPtr - nPtrNeg, 21, (int)(endPtr - nPtrNeg));
    return 0;
}

void PosixStdlibStrtoullFuncTestExt(void)
{
    RUN_ONE_TESTCASE_M(testStdlibStrtoullNeg001, TEST_FN_LIB_MISC);
    return;
}
