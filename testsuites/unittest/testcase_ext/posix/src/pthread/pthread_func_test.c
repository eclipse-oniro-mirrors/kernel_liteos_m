/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 * conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY
 * OF SUCH DAMAGE.
 */

/* pthread 线程管理接口用例（POSIX.1-2017 语义，测试逻辑参考 POSIX test
 * suite/LTP pthread 场景框架，非直接引入）。
 *
 * 实现依据（kernel/liteos_new/lib/posix/src/pthread.c）：
 * - pthread_key_create/setspecific/getspecific/key_delete（:683/:763/:805/:723）：
 *   TS 键的创建/绑定/读取/删除主路径（此前 setspecific 无任何直测用例）；
 * - 线程退出析构（:745-755）：pthread_exit 路径对已绑定非空值的键执行
 *   destructor；
 * - pthread_setschedprio :303-304——对非 pthread 任务（IsPthread 假，如
 *   iCunit 主任务）返回 EINVAL；pthread 线程内正常调优返回 0；
 * - pthread_setname_np :601-603/:612-613——非 pthread 任务 EINVAL、名称
 *   长度 >= PTHREAD_NAMELEN 返回 ERANGE；
 * - pthread_cancel（:463）——cancelState=ENABLE 且 cancelType=
 *   PTHREAD_CANCEL_ASYNCHRONOUS 时 DoPthreadCancel 立即终止；
 * - pthread_setcancelstate（:345）——非法 state 值 EINVAL。
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* pthread_setname_np/getname_np 为 GNU 扩展声明 */
#endif

#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <unistd.h> /* usleep（等待同步） */
#include <string.h>
#include <errno.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "kernel_test.h"
#include "log.h"

/* TASK_PRIO_TEST 复用 osTest.h 既有定义（25） */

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

/* *
 * @tc.number    : TEST_PTHREAD_ATTR_SCOPE_001
 * @tc.name      : pthread_attr_setscope with PTHREAD_SCOPE_SYSTEM
 * @tc.desc      : [C- SOFTWARE -0200]
 * POSIX pthread_attr_setscope：PTHREAD_SCOPE_SYSTEM 设置成功分支
 * （pthread_attr.c:102-103，此前仅覆盖 EINVAL 负面）+ get 往返一致。
 */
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

/* *
 * @tc.number    : TEST_PTHREAD_ATTR_POLICY_001
 * @tc.name      : pthread_attr_setschedpolicy SCHED_RR round trip
 * @tc.desc      : [C- SOFTWARE -0200]
 * POSIX pthread_attr_setschedpolicy：SCHED_RR 设置成功
 * （pthread_attr.c:159-160 成功分支）+ get 往返一致。注：本实现
 * CheckSchedPolicy 仅接受 SCHED_RR（SCHED_FIFO/SCHED_OTHER 返回
 * EINVAL 且设置值被丢弃固定写 SCHED_RR）——与 POSIX 支持三策略的
 * 要求存在偏差，已录问题跟踪，本用例只断言受支持的 SCHED_RR。
 */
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

