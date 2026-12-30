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


#include "It_posix_signal.h"
#include <pthread.h>

#include <errno.h>
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
extern int pthread_attr_setaffinity_np(pthread_attr_t *attr, size_t cpusetsize, const cpu_set_t *cpuset);
#endif

static volatile int g_sig094Ready = 0;
static volatile int g_sig094WaitDone = 0;

static VOID Sig094Handler(int sig)
{
    (VOID)sig;
}

/**
 * @tc.number    SUB_KERNEL_POSIX_SIGNAL_SIGWAITINFO_001
 * @tc.name      sigwaitinfo cross-task blocking wait normal path
 * @tc.desc      [C- SOFTWARE -0200]
 */
static VOID *WaiterTask094(VOID *arg)
{
    sigset_t set;
    siginfo_t info;
    int ret;

    (VOID)arg;

    (VOID)signal(SIGUSR2, Sig094Handler);

    (VOID)sigemptyset(&set);
    (VOID)sigaddset(&set, SIGUSR2);
    (VOID)memset_s(&info, sizeof(info), 0, sizeof(info));

    g_sig094Ready = 1;
    ret = sigwaitinfo(&set, &info);

    ICUNIT_GOTO_EQUAL(ret, SIGUSR2, ret, EXIT);

    ICUNIT_GOTO_EQUAL(info.si_signo, SIGUSR2, info.si_signo, EXIT);

    g_sig094WaitDone = 1;

EXIT:
    return NULL;
}

/* Summary: pthread_attr_init/pthread_attr_setschedparam/pthread_attr_setinheritsched; expects OK, g_sig094Ready=1. */
static UINT32 Testcase094(VOID)
{
    int ret;
    pthread_t waiterThread;
    pthread_attr_t waiterAttr;
    struct sched_param sp;
    UINT32 i;

    g_sig094Ready = 0;
    g_sig094WaitDone = 0;

    ret = pthread_attr_init(&waiterAttr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    sp.sched_priority = LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO;
    (VOID)pthread_attr_setschedparam(&waiterAttr, &sp);
    (VOID)pthread_attr_setinheritsched(&waiterAttr, PTHREAD_EXPLICIT_SCHED);

#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t cpuset;
        (void)memset_s(&cpuset, sizeof(cpu_set_t), 0, sizeof(cpu_set_t));
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
        (VOID)pthread_attr_setaffinity_np(&waiterAttr, sizeof(cpu_set_t), &cpuset);
    }
#endif
    ret = pthread_create(&waiterThread, &waiterAttr, WaiterTask094, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    for (i = 0; i < 100; i++) {
        if (g_sig094Ready == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_sig094Ready, 1, g_sig094Ready, EXIT_JOIN);
    LOS_TaskDelay(2);

    ret = pthread_kill(waiterThread, SIGUSR2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

    for (i = 0; i < 100; i++) {
        if (g_sig094WaitDone == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_sig094WaitDone, 1, g_sig094WaitDone, EXIT_JOIN);

EXIT_JOIN:
    (VOID)pthread_join(waiterThread, NULL);
EXIT_ATTR:
    (VOID)pthread_attr_destroy(&waiterAttr);
    return LOS_OK;
}

/**
 * @tc.number    SUB_KERNEL_POSIX_SIGNAL_SIGWAIT_001
 * @tc.name      sigwait invalid-parameter stub contract
 * @tc.desc      [C- SOFTWARE -0200]
 */
VOID ItPosixSignal094(VOID)
{
    TEST_ADD_CASE("ItPosixSignal094", Testcase094, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}

/* Summary: sigwait(NULL); expects -1, errno=EINVAL. */
static UINT32 Testcase095(VOID)
{
    sigset_t set;
    int sig;
    int ret;

    sig = -1;
    ret = sigwait(NULL, &sig);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    (VOID)sigemptyset(&set);
    sig = -1;
    ret = sigwait(&set, &sig);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    return LOS_OK;
}

VOID ItPosixSignal095(VOID)
{
    TEST_ADD_CASE("ItPosixSignal095", Testcase095, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}