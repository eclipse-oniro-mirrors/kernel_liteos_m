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
#include "time.h"
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
extern int pthread_attr_setaffinity_np(pthread_attr_t *attr, size_t cpusetsize, const cpu_set_t *cpuset);
#endif

static pthread_mutex_t g_mux076;
static volatile int g_mux076Step = 0;

static void *HolderTask076(void *arg)
{
    int ret;

    ret = pthread_mutex_lock(&g_mux076);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    g_mux076Step = 1;
    LOS_TaskDelay(10);

    g_mux076Step = 2;
    pthread_mutex_unlock(&g_mux076);
EXIT:
    return NULL;
}

/* Summary: pthread_mutex_init/pthread_attr_init/pthread_attr_setschedparam(&g_mux076); expects OK/ETIMEDOUT. */
static UINT32 Testcase(void)
{
    int ret;
    pthread_t holderThread;
    pthread_attr_t holderAttr;
    struct sched_param sp;
    struct timespec ts;

    g_mux076Step = 0;

    ret = pthread_mutex_init(&g_mux076, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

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
    ret = pthread_create(&holderThread, &holderAttr, HolderTask076, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);

    LOS_TaskDelay(1);

    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += 5000000;
    if (ts.tv_nsec >= 1000000000) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000;
    }
    ret = pthread_mutex_timedlock(&g_mux076, &ts);
    ICUNIT_GOTO_EQUAL(ret, ETIMEDOUT, ret, EXIT_JOIN);

    while (g_mux076Step < 2) {
        LOS_TaskDelay(1);
    }

    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += 2;
    ret = pthread_mutex_timedlock(&g_mux076, &ts);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);
    pthread_mutex_unlock(&g_mux076);

EXIT_JOIN:
    PosixPthreadDestroy(&holderAttr, holderThread);
    pthread_mutex_destroy(&g_mux076);
    return LOS_OK;

EXIT_MUTEX:
    pthread_attr_destroy(&holderAttr);
    pthread_mutex_destroy(&g_mux076);
    return LOS_NOK;
}

VOID ItPosixMux076(void)
{
    TEST_ADD_CASE("ItPosixMux076", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
