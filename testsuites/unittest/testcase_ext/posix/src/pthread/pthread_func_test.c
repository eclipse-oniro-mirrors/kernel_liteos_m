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

/* Cases for the pthread thread management interfaces (POSIX.1-2017 semantics). */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"


/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixPthreadMgmtFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixPthread, PosixPthreadMgmtFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixPthreadMgmtFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixPthreadMgmtFuncTestSuiteTearDown(void)
{
    return TRUE;
}

RUN_TEST_SUITE(PosixPthreadMgmtFuncTestSuite);

/* @brief Tests testPthreadAttrScope001. */
LITE_TEST_CASE(PosixPthreadMgmtFuncTestSuite, testPthreadAttrScope001, Function | MediumTest | Level1)
{
    pthread_attr_t attr;
    int scope = -1;
    int ret;

    ret = pthread_attr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_setscope(&attr, PTHREAD_SCOPE_SYSTEM);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_getscope(&attr, &scope);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(scope, PTHREAD_SCOPE_SYSTEM, scope);

    (void)pthread_attr_destroy(&attr);
    return 0;
}

/* @brief Tests testPthreadAttrPolicy001. */
LITE_TEST_CASE(PosixPthreadMgmtFuncTestSuite, testPthreadAttrPolicy001, Function | MediumTest | Level1)
{
    pthread_attr_t attr;
    int policy = -1;
    int ret;

    ret = pthread_attr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_setschedpolicy(&attr, SCHED_RR);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_attr_getschedpolicy(&attr, &policy);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(policy, SCHED_RR, policy);

    (void)pthread_attr_destroy(&attr);
    return 0;
}

void PosixPthreadMgmtFuncTest(void)
{
    LOG("begin PosixPthreadMgmtFuncTest....");
    RUN_ONE_TESTCASE(testPthreadAttrScope001);
    RUN_ONE_TESTCASE(testPthreadAttrPolicy001);
    return;
}

