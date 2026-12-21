/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* 用例简要描述: 线程调度参数设置与回读：非法参数 EINVAL、非 SCHED_RR 策略 ENOTSUP、无效线程 ESRCH，合法设置后回读一致 */

#include "It_posix_pthread.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

#define PTHREAD045_SPIN 100U

#define PTHREAD045_PRIO  ((INT32)LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO + 2)

static volatile INT32 g_pthread045State = 0;
static volatile INT32 g_pthread045Release = 0;

static VOID *Pthread045Child(VOID *arg)
{
    (VOID)arg;
    g_pthread045State = 1;
    while (g_pthread045Release == 0) {
        (VOID)LOS_TaskDelay(1);
    }
    return NULL;
}

static BOOL Pthread045ChildRunning(VOID)
{
    UINT32 spin;

    for (spin = 0; spin < PTHREAD045_SPIN; spin++) {
        if (g_pthread045State == 1) {
            break;
        }
        (VOID)LOS_TaskDelay(1);
    }
    return (g_pthread045State == 1) ? TRUE : FALSE;
}

static UINT32 Testcase(VOID)
{
    pthread_t thread;
    struct sched_param param;
    struct sched_param read = {0};
    INT32 policy = -1;
    INT32 ret;

    (VOID)memset_s(&param, sizeof(param), 0, sizeof(param));
    g_pthread045State = 0;
    g_pthread045Release = 0;
    ret = pthread_create(&thread, NULL, Pthread045Child, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    if (Pthread045ChildRunning() != TRUE) {
        goto EXIT;
    }

    param.sched_priority = PTHREAD045_PRIO;
    ret = pthread_setschedparam(thread, SCHED_RR, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    param.sched_priority = -1;
    ret = pthread_setschedparam(thread, SCHED_RR, &param);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    param.sched_priority = LOS_TASK_PRIORITY_LOWEST;
    ret = pthread_setschedparam(thread, SCHED_RR, &param);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    param.sched_priority = PTHREAD045_PRIO;
    ret = pthread_setschedparam(thread, SCHED_FIFO, &param);
    ICUNIT_GOTO_EQUAL(ret, ENOTSUP, ret, EXIT);

    ret = pthread_setschedparam((pthread_t)-1, SCHED_RR, &param);
    ICUNIT_GOTO_EQUAL(ret, ESRCH, ret, EXIT);

    ret = pthread_getschedparam((pthread_t)-1, &policy, &read);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_getschedparam(thread, NULL, &read);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_getschedparam(thread, &policy, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_setschedparam(thread, SCHED_RR, &param);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    read.sched_priority = -1;
    ret = pthread_getschedparam(thread, &policy, &read);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(policy, SCHED_RR, policy, EXIT);
    ICUNIT_GOTO_EQUAL(read.sched_priority, PTHREAD045_PRIO, read.sched_priority, EXIT);

EXIT:
    g_pthread045Release = 1;
    ret = pthread_join(thread, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
}

VOID ItPosixPthread045(VOID)
{
    TEST_ADD_CASE("ItPosixPthread045", Testcase, TEST_LIB, TEST_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
