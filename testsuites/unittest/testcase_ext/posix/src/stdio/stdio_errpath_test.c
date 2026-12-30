/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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

/* stdio error-path cases that raise line coverage of the musl stdio port. */

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <fcntl.h>
#include <unistd.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"

#ifdef LOSCFG_SUPPORT_FATFS
#define LTREE_ROOT "system"
#endif

#ifdef LOSCFG_SUPPORT_LITTLEFS
#define LTREE_ROOT "/littlefs"
#endif


/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixStdioErrpathFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdio, PosixStdioErrpathFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdioErrpathFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdioErrpathFuncTestSuiteTearDown(void)
{
    return TRUE;
}

#ifdef LTREE_ROOT

/* @brief Tests testStdioErrpathFwriteRdonly001. */
LITE_TEST_CASE(PosixStdioErrpathFuncTestSuite, testStdioErrpathFwriteRdonly001, Function | MediumTest | Level1)
{
    const char fileName[] = LTREE_ROOT"/FWR_R0";
    FILE *fp = NULL;
    int ret;

    (void)remove(fileName);
    fp = fopen(fileName, "w");
        if (fp == NULL) {
        if (errno == ENOENT) {
            dprintf("  [Skip]-%s: FS root %s not mounted, skipped\n", __func__, LTREE_ROOT);
            return 0;
        }
        ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    }
    ret = fclose(fp);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fp = fopen(fileName, "r");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);

    ret = fwrite("xx", 1, 2, fp);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = fclose(fp);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = remove(fileName);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(fileName);
    return 0;
}

#endif /* LTREE_ROOT */

RUN_TEST_SUITE(PosixStdioErrpathFuncTestSuite);

void PosixStdioErrpathFuncTest(void)
{
    LOG("begin PosixStdioErrpathFuncTest....");
#ifdef LTREE_ROOT
    RUN_ONE_TESTCASE(testStdioErrpathFwriteRdonly001);
#endif /* LTREE_ROOT */
    return;
}
