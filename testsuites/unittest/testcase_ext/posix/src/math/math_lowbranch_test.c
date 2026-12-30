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


#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>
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
 * @param        : test suit name is PosixMathLowBranchFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixMathLowBranchFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixMathLowBranchFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixMathLowBranchFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* @brief Tests testMathSqrtSubnormalScale001. */
LITE_TEST_CASE(PosixMathLowBranchFuncTestSuite, testMathSqrtSubnormalScale001, Function | MediumTest | Level1)
{
    double tiny = 4.9406564584124654e-324; /* DBL_TRUE_MIN */
    double ret = sqrt(tiny * 4.0);
    /* sqrt(4*TRUE_MIN) = 2*sqrt(TRUE_MIN) ≈ 4.45e-162 */
    ICUNIT_ASSERT_EQUAL(ret > 4.4e-162 && ret < 4.5e-162, 1, 0);

    ret = sqrt(tiny);
    ICUNIT_ASSERT_EQUAL(ret > 2.2e-162 && ret < 2.23e-162, 1, 0);
    return 0;
}

/* @brief Tests testMathFmodExtreme001. */
LITE_TEST_CASE(PosixMathLowBranchFuncTestSuite, testMathFmodExtreme001, Function | MediumTest | Level1)
{
    double tiny = 4.9406564584124654e-324;
    double ret;

    ret = fmod(3.7, INFINITY);
    ICUNIT_ASSERT_EQUAL(ret, 3.7, 0);
    ret = fmod(3.7, -INFINITY);
    ICUNIT_ASSERT_EQUAL(ret, 3.7, 0);

    ret = fmod(INFINITY, 2.0);
    ICUNIT_ASSERT_EQUAL(isnan(ret), 1, 0);

    ret = fmod(3.7, 3.7);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = fmod(tiny, 2.0);
    ICUNIT_ASSERT_EQUAL(ret, tiny, 0);

    ret = fmod(tiny * 3.0, tiny);
    ICUNIT_ASSERT_EQUAL(ret, tiny * 0.0 + 0.0, 0); /* 3*tiny mod tiny = 0 */

    ret = fmod(tiny * 8.0, tiny * 2.0);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);

    ret = fmod(1e308, tiny);
    ICUNIT_ASSERT_EQUAL(ret >= 0.0, 1, 0);
    return 0;
}

/* @brief Tests testMathScalbnMid001. */
LITE_TEST_CASE(PosixMathLowBranchFuncTestSuite, testMathScalbnMid001, Function | MediumTest | Level1)
{
    double ret;

    ret = scalbn(0.5, 1100);
    ICUNIT_ASSERT_EQUAL(ret == INFINITY, 1, 0);

    ret = scalbn(0x1p-100, 1030);
    ICUNIT_ASSERT_EQUAL(ret, 0x1p930, 0);

    ret = scalbn(0x1p-1074, 2069);
    ICUNIT_ASSERT_EQUAL(ret, 0x1p995, 0);

    ret = scalbn(0.5, 5000);
    ICUNIT_ASSERT_EQUAL(ret == INFINITY, 1, 0);

    ret = scalbn(1.0, -2200);
    ICUNIT_ASSERT_EQUAL(ret, 0.0, 0);
    return 0;
}

#ifdef LTREE_ROOT

/* @brief Tests testStdioFlushNull001. */
LITE_TEST_CASE(PosixMathLowBranchFuncTestSuite, testStdioFlushNull001, Function | MediumTest | Level1)
{
    const char fileName[] = LTREE_ROOT"/FLSH_N0";
    FILE *fp = NULL;
    int ret;

    (void)remove(fileName);
    fp = fopen(fileName, "w+");
        if (fp == NULL) {
        if (errno == ENOENT) {
            dprintf("  [Skip]-%s: FS root %s not mounted, skipped\n", __func__, LTREE_ROOT);
            return 0;
        }
        ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    }

    const char pad64[] = "pending+pending+pending+pending+pending+pending+pend00";
    ret = fwrite(pad64, 1, strlen(pad64), fp);
    ICUNIT_GOTO_EQUAL(ret, strlen(pad64), ret, EXIT);

    ret = fflush(NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = fflush(NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    rewind(fp);
    char buf[16] = { 0 };
    ret = fread(buf, 1, 7, fp);
    ICUNIT_GOTO_EQUAL(ret, 7, ret, EXIT);
    ICUNIT_GOTO_EQUAL(strncmp(buf, "pending", 7), 0, 0, EXIT);

    ret = fread(buf, 1, 7, fp);
    ICUNIT_GOTO_EQUAL(ret, 7, ret, EXIT);
    ICUNIT_GOTO_EQUAL(strncmp(buf, "+pendin", 7), 0, 0, EXIT);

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

RUN_TEST_SUITE(PosixMathLowBranchFuncTestSuite);

void PosixMathLowBranchFuncTest(void)
{
    LOG("begin PosixMathLowBranchFuncTest....");
    RUN_ONE_TESTCASE(testMathSqrtSubnormalScale001);
    RUN_ONE_TESTCASE(testMathFmodExtreme001);
    RUN_ONE_TESTCASE(testMathScalbnMid001);
#ifdef LTREE_ROOT
    RUN_ONE_TESTCASE(testStdioFlushNull001);
#endif

    return;
}
