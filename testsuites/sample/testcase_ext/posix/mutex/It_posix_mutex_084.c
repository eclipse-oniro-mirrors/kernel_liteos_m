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

#include "It_posix_mutex.h"
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
#endif
#ifdef LOSCFG_KERNEL_SMP
extern int pthread_attr_setaffinity_np(pthread_attr_t *attr, size_t cpusetsize, const cpu_set_t *cpuset);
#endif

static pthread_mutex_t g_mux084;
static volatile int g_mux084Step = 0;
static volatile int g_mux084HolderPrio = -1;
static volatile int g_mux084WaiterPending = 0;

static void *HighPrioWaiter084(void *arg)
{
    int ret;
    g_mux084WaiterPending = 1;

    ret = pthread_mutex_lock(&g_mux084);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    pthread_mutex_unlock(&g_mux084);
EXIT:
    return NULL;
}

static void *LowPrioHolder084(void *arg)
{
    int ret;
    UINT32 myTaskID = LOS_CurTaskIDGet();

    ret = pthread_mutex_lock(&g_mux084);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    g_mux084Step = 1;

    TEST_DELAY(g_mux084WaiterPending, 1, TEST_WAIT_TIMEOUT);
    ICUNIT_GOTO_EQUAL(g_mux084WaiterPending, 1, g_mux084WaiterPending, EXIT);

    g_mux084HolderPrio = (int)LOS_TaskPriGet(myTaskID);

    g_mux084Step = 2;
    pthread_mutex_unlock(&g_mux084);
EXIT:
    return NULL;
}

/* Summary: pthread_mutexattr_init/pthread_mutexattr_setprotocol/pthread_mutex_init; expects OK, g_mux084Step=1. */
static UINT32 Testcase(void)
{
    int ret;
    pthread_t holderThread, waiterThread;
    pthread_attr_t holderAttr, waiterAttr;
    struct sched_param sp;
    pthread_mutexattr_t muxAttr;

    g_mux084Step = 0;
    g_mux084HolderPrio = -1;
    g_mux084WaiterPending = 0;

    ret = pthread_mutexattr_init(&muxAttr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_mutexattr_setprotocol(&muxAttr, PTHREAD_PRIO_INHERIT);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_mutex_init(&g_mux084, &muxAttr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (VOID)pthread_mutexattr_destroy(&muxAttr);

    ret = pthread_attr_init(&holderAttr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    sp.sched_priority = MUTEX_TEST_LOW_PRIO;
    pthread_attr_setschedparam(&holderAttr, &sp);
    pthread_attr_setinheritsched(&holderAttr, PTHREAD_EXPLICIT_SCHED);

#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t cpuset;
        (void)memset_s(&cpuset, sizeof(cpu_set_t), 0, sizeof(cpu_set_t));
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
        (VOID)pthread_attr_setaffinity_np(&holderAttr, sizeof(cpu_set_t), &cpuset);
    }
#endif
    ret = pthread_create(&holderThread, &holderAttr, LowPrioHolder084, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    TEST_DELAY(g_mux084Step, 1, TEST_WAIT_TIMEOUT);
    ICUNIT_GOTO_EQUAL(g_mux084Step, 1, g_mux084Step, EXIT_HOLDER);

    LOS_TaskDelay(1);

    ret = pthread_attr_init(&waiterAttr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_HOLDER);
    sp.sched_priority = MUTEX_TEST_HIGH_PRIO;
    pthread_attr_setschedparam(&waiterAttr, &sp);
    pthread_attr_setinheritsched(&waiterAttr, PTHREAD_EXPLICIT_SCHED);

#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t cpuset;
        (void)memset_s(&cpuset, sizeof(cpu_set_t), 0, sizeof(cpu_set_t));
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
        (VOID)pthread_attr_setaffinity_np(&waiterAttr, sizeof(cpu_set_t), &cpuset);
    }
#endif
    ret = pthread_create(&waiterThread, &waiterAttr, HighPrioWaiter084, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_WAITER_ATTR);

    TEST_DELAY(g_mux084Step, 2, TEST_WAIT_TIMEOUT);
    ICUNIT_GOTO_EQUAL(g_mux084Step, 2, g_mux084Step, EXIT_JOIN);

    ICUNIT_GOTO_EQUAL(g_mux084HolderPrio, MUTEX_TEST_HIGH_PRIO, g_mux084HolderPrio, EXIT_JOIN);

EXIT_JOIN:
    PosixPthreadDestroy(&waiterAttr, waiterThread);
EXIT_WAITER_ATTR:
    pthread_attr_destroy(&waiterAttr);
EXIT_HOLDER:
    PosixPthreadDestroy(&holderAttr, holderThread);
EXIT_ATTR:
    pthread_attr_destroy(&holderAttr);
    pthread_mutex_destroy(&g_mux084);
    return LOS_OK;
}

VOID ItPosixMux084(void)
{
    TEST_ADD_CASE("ItPosixMux084", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
