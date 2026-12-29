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
 * Extension test cases split from isxdigit_test.c (baseline cases stay in the original file).
 */

#include <ctype.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"


/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is CmsisTaskFuncTestSuite
 */
LITE_TEST_SUIT(Posix, Posixtimer, PosixCTypeIsxdigitTest);

/* *
 * @tc.number    : TEST_CTYPE_ISXDIGIT_011
 * @tc.name      : count isxdigit-true characters over the whole ascii table
 * @tc.desc      : [C- SOFTWARE -0200]
 * 移植自 musl libc-test/src/functionalext/supplement/ctype/isxdigit.c:86-95
 * （isxdigit_0600）：枚举 ASCII 0..127，十六进制数字字符共 22 个
 * （10 数字 + 6 小写 a-f + 6 大写 A-F）。
 */
LITE_TEST_CASE(PosixCTypeIsxdigitTest, testCtypeIsxdigitCount001, Function | MediumTest | Level1)
{
    int total = 0;
    int i;
    /* 全 ASCII 枚举计数：isxdigit 为真的字符共 22 个 */
    for (i = 0; i < 128; i++) {
        if (isxdigit(i)) {
            total++;
        }
    }
    ICUNIT_ASSERT_EQUAL(total, 22, total);
    return 0;
}

void PosixIsxdigitFuncTestExt(void)
{
    RUN_ONE_TESTCASE_M(testCtypeIsxdigitCount001, TEST_FN_LIB_STRING);
    return;
}
