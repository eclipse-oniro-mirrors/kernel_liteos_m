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

#include "It_posix_signal.h"
#include "pthread.h"
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
extern int pthread_attr_setaffinity_np(pthread_attr_t *attr, size_t cpusetsize, const cpu_set_t *cpuset);
#endif

static volatile int g_sig090Received = 0;

static void SigHandler090(int sig)
{
    g_sig090Received = sig;
}

static void *SenderTask090(void *arg)
{
    int ret;
    UINT32 targetTid = *(UINT32 *)arg;

    LOS_TaskDelay(2);

    ret = pthread_kill((pthread_t)targetTid, SIGUSR2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    return NULL;
}

/* Summary: pthread_attr_init/pthread_attr_setschedparam; expects OK, g_sig090Received=SIGUSR2. */
static UINT32 Testcase(void)
{
    int ret;
    pthread_t senderThread;
    pthread_attr_t senderAttr;
    struct sched_param sp;
    struct sigaction sa, oldSa;
    UINT32 targetTid;

    g_sig090Received = 0;
    targetTid = LOS_CurTaskIDGet();

    sa.sa_handler = SigHandler090;
    sa.sa_flags = 0;
    (void)sigemptyset(&sa.sa_mask);

    ret = sigaction(SIGUSR2, &sa, &oldSa);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_init(&senderAttr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    sp.sched_priority = LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO;
    pthread_attr_setschedparam(&senderAttr, &sp);
    pthread_attr_setinheritsched(&senderAttr, PTHREAD_EXPLICIT_SCHED);

#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t cpuset;
        (void)memset_s(&cpuset, sizeof(cpu_set_t), 0, sizeof(cpu_set_t));
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
        (VOID)pthread_attr_setaffinity_np(&senderAttr, sizeof(cpu_set_t), &cpuset);
    }
#endif
    ret = pthread_create(&senderThread, &senderAttr, SenderTask090, &targetTid);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_SA);

    LOS_TaskDelay(4);

    ICUNIT_GOTO_EQUAL(g_sig090Received, SIGUSR2, g_sig090Received, EXIT_JOIN);

EXIT_JOIN:
    pthread_join(senderThread, NULL);
    pthread_attr_destroy(&senderAttr);
    sigaction(SIGUSR2, &oldSa, NULL);
    return LOS_OK;

EXIT_SA:
    pthread_attr_destroy(&senderAttr);
    sigaction(SIGUSR2, &oldSa, NULL);
    return LOS_NOK;
}

VOID ItPosixSignal090(void)
{
    TEST_ADD_CASE("ItPosixSignal090", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
