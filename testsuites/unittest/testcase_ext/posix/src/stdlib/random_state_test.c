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


#include <stdlib.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"

#define RANDOM_STATE_SIZE_128 128
#define RANDOM_STATE_SIZE_16  16
#define RANDOM_STATE_SIZE_TINY 4

#define RANDOM_LCG31_SEED_1_STEP1 1103527590L
#define RANDOM_LCG31_SEED_1_STEP2 377401575L

static char g_stateBufA[RANDOM_STATE_SIZE_128];
static char g_stateBufB[RANDOM_STATE_SIZE_128];
static char g_stateBufSmall[RANDOM_STATE_SIZE_16];
static char g_stateBufTiny[RANDOM_STATE_SIZE_TINY];

static char g_tierBuf64A[64];
static char g_tierBuf64B[64];
static char g_tierBuf256A[256];
static char g_tierBuf256B[256];
static char g_tierBuf40A[40];
static char g_tierBuf40B[40];

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixStdlibRandomStateTest
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixStdlibRandomStateTest);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdlibRandomStateTestSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdlibRandomStateTestTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* @brief Tests testStdlibInitstate001. */
LITE_TEST_CASE(PosixStdlibRandomStateTest, testStdlibInitstate001, Function | MediumTest | Level1)
{
    char *saved = NULL;
    char *old = NULL;
    long a1, a2, a3;
    long b1, b2, b3;

    old = initstate(1, g_stateBufTiny, sizeof(g_stateBufTiny));
    ICUNIT_ASSERT_EQUAL(old, NULL, 0);

    saved = initstate(100, g_stateBufA, sizeof(g_stateBufA));
    ICUNIT_ASSERT_NOT_EQUAL(saved, NULL, 0);

    a1 = random();
    a2 = random();
    a3 = random();
    ICUNIT_ASSERT_WITHIN_EQUAL(a1, 0, 0x7fffffff, (int)a1);
    ICUNIT_ASSERT_WITHIN_EQUAL(a2, 0, 0x7fffffff, (int)a2);
    ICUNIT_ASSERT_WITHIN_EQUAL(a3, 0, 0x7fffffff, (int)a3);

    old = initstate(100, g_stateBufB, sizeof(g_stateBufB));
    ICUNIT_ASSERT_NOT_EQUAL(old, NULL, 0);

    b1 = random();
    b2 = random();
    b3 = random();
    ICUNIT_ASSERT_EQUAL(b1, a1, (int)b1);
    ICUNIT_ASSERT_EQUAL(b2, a2, (int)b2);
    ICUNIT_ASSERT_EQUAL(b3, a3, (int)b3);

    (void)setstate(saved);
    return 0;
}

/* @brief Tests testStdlibSetstate001. */
LITE_TEST_CASE(PosixStdlibRandomStateTest, testStdlibSetstate001, Function | MediumTest | Level1)
{
    char *saved = NULL;
    char *cur = NULL;
    long a1, a2, b1, b2, r3, s3;

    saved = initstate(200, g_stateBufA, sizeof(g_stateBufA));
    ICUNIT_ASSERT_NOT_EQUAL(saved, NULL, 0);
    a1 = random();
    a2 = random();

    cur = initstate(200, g_stateBufB, sizeof(g_stateBufB));
    ICUNIT_ASSERT_EQUAL(cur, g_stateBufA, 0);
    b1 = random();
    b2 = random();
    ICUNIT_ASSERT_EQUAL(b1, a1, (int)(b1 - a1));
    ICUNIT_ASSERT_EQUAL(b2, a2, (int)(b2 - a2));

    cur = setstate(g_stateBufA);
    ICUNIT_ASSERT_EQUAL(cur, g_stateBufB, 0);

    r3 = random();
    (void)setstate(g_stateBufB);
    s3 = random();
    ICUNIT_ASSERT_EQUAL(r3, s3, (int)(r3 - s3));

    (void)setstate(saved);
    return 0;
}

/* @brief Tests testStdlibInitstateDegenerate001. */
LITE_TEST_CASE(PosixStdlibRandomStateTest, testStdlibInitstateDegenerate001, Function | MediumTest | Level1)
{
    char *saved = NULL;
    long r1, r2;
    char *retNull = NULL;

    saved = initstate(1, g_stateBufSmall, sizeof(g_stateBufSmall));
    ICUNIT_ASSERT_NOT_EQUAL(saved, NULL, 0);

    r1 = random();
    ICUNIT_ASSERT_EQUAL(r1, RANDOM_LCG31_SEED_1_STEP1, (int)r1);

    r2 = random();
    ICUNIT_ASSERT_EQUAL(r2, RANDOM_LCG31_SEED_1_STEP2, (int)r2);

    retNull = initstate(1, g_stateBufTiny, sizeof(g_stateBufTiny));
    ICUNIT_ASSERT_EQUAL(retNull, NULL, 0);

    (void)setstate(saved);
    return 0;
}

/* @brief Tests testStdlibInitstateTiers001. */
LITE_TEST_CASE(PosixStdlibRandomStateTest, testStdlibInitstateTiers001, Function | MediumTest | Level1)
{
    char *saved = NULL;
    char *old = NULL;
    long a1, a2, a3;
    long b1, b2, b3;

    saved = initstate(7, g_tierBuf64A, sizeof(g_tierBuf64A));
    ICUNIT_ASSERT_NOT_EQUAL(saved, NULL, 0);
    a1 = random();
    a2 = random();
    a3 = random();
    ICUNIT_ASSERT_WITHIN_EQUAL(a1, 0, 0x7fffffff, (int)a1);
    ICUNIT_ASSERT_WITHIN_EQUAL(a2, 0, 0x7fffffff, (int)a2);
    ICUNIT_ASSERT_WITHIN_EQUAL(a3, 0, 0x7fffffff, (int)a3);
    old = initstate(7, g_tierBuf64B, sizeof(g_tierBuf64B));
    ICUNIT_ASSERT_EQUAL(old, g_tierBuf64A, 0);
    b1 = random();
    b2 = random();
    b3 = random();
    ICUNIT_ASSERT_EQUAL(b1, a1, (int)b1);
    ICUNIT_ASSERT_EQUAL(b2, a2, (int)b2);
    ICUNIT_ASSERT_EQUAL(b3, a3, (int)b3);

    (void)initstate(9, g_tierBuf256A, sizeof(g_tierBuf256A));
    a1 = random();
    a2 = random();
    ICUNIT_ASSERT_WITHIN_EQUAL(a1, 0, 0x7fffffff, (int)a1);
    ICUNIT_ASSERT_WITHIN_EQUAL(a2, 0, 0x7fffffff, (int)a2);
    (void)initstate(9, g_tierBuf256B, sizeof(g_tierBuf256B));
    b1 = random();
    b2 = random();
    ICUNIT_ASSERT_EQUAL(b1, a1, (int)b1);
    ICUNIT_ASSERT_EQUAL(b2, a2, (int)b2);

    (void)initstate(11, g_tierBuf40A, sizeof(g_tierBuf40A));
    a1 = random();
    a2 = random();
    ICUNIT_ASSERT_WITHIN_EQUAL(a1, 0, 0x7fffffff, (int)a1);
    ICUNIT_ASSERT_WITHIN_EQUAL(a2, 0, 0x7fffffff, (int)a2);
    old = initstate(11, g_tierBuf40B, sizeof(g_tierBuf40B));
    ICUNIT_ASSERT_NOT_EQUAL(old, NULL, 0);
    b1 = random();
    b2 = random();
    ICUNIT_ASSERT_EQUAL(b1, a1, (int)b1);
    ICUNIT_ASSERT_EQUAL(b2, a2, (int)b2);

    (void)setstate(saved);
    return 0;
}

/* @brief Tests testStdlibSrand001. */
LITE_TEST_CASE(PosixStdlibRandomStateTest, testStdlibSrand001, Function | MediumTest | Level1)
{
    static const int loopCount = 8;
    int seqA[8] = {0};
    int seqB[8] = {0};
    long randA[3] = {0};
    long randB[3] = {0};
    int i;

    srand(42);
    for (i = 0; i < loopCount; i++) {
        seqA[i] = rand();
        ICUNIT_ASSERT_WITHIN_EQUAL(seqA[i], 0, RAND_MAX, seqA[i]);
    }
    srand(42);
    for (i = 0; i < loopCount; i++) {
        seqB[i] = rand();
        ICUNIT_ASSERT_EQUAL(seqB[i], seqA[i], seqB[i]);
    }

    srandom(7);
    randA[0] = random();
    randA[1] = random();
    randA[2] = random();
    ICUNIT_ASSERT_WITHIN_EQUAL(randA[0], 0, 0x7fffffff, (int)randA[0]);
    ICUNIT_ASSERT_WITHIN_EQUAL(randA[1], 0, 0x7fffffff, (int)randA[1]);
    ICUNIT_ASSERT_WITHIN_EQUAL(randA[2], 0, 0x7fffffff, (int)randA[2]);
    srandom(7);
    randB[0] = random();
    randB[1] = random();
    randB[2] = random();
    ICUNIT_ASSERT_EQUAL(randB[0], randA[0], (int)randB[0]);
    ICUNIT_ASSERT_EQUAL(randB[1], randA[1], (int)randB[1]);
    ICUNIT_ASSERT_EQUAL(randB[2], randA[2], (int)randB[2]);
    return 0;
}

RUN_TEST_SUITE(PosixStdlibRandomStateTest);

void PosixStdlibRandomStateFuncTest(void)
{
    LOG("begin PosixStdlibRandomStateFuncTest....");
    RUN_ONE_TESTCASE_M(testStdlibInitstate001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testStdlibSetstate001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testStdlibInitstateDegenerate001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testStdlibInitstateTiers001, TEST_FN_LIB_MATH);
    RUN_ONE_TESTCASE_M(testStdlibSrand001, TEST_FN_LIB_MATH);

    return;
}
