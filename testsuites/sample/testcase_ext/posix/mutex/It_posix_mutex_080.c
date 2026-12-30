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
extern int pthread_attr_setaffinity_np(pthread_attr_t *attr, size_t cpusetsize, const cpu_set_t *cpuset);
#endif

static pthread_mutex_t g_mux080;
static volatile int g_mux080Step = 0;

static void *NonOwnerTask080(void *arg)
{
    int ret;

    while (g_mux080Step < 1) {
        LOS_TaskDelay(1);
    }

    ret = pthread_mutex_unlock(&g_mux080);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    g_mux080Step = 2;
EXIT:
    return NULL;
}

/* Summary: pthread_mutex_init/pthread_attr_init/pthread_attr_setschedparam(&g_mux080); expects OK, g_mux080Step=2. */
static UINT32 Testcase(void)
{
    int ret;
    pthread_t nonOwnerThread;
    pthread_attr_t attr;
    struct sched_param sp;

    g_mux080Step = 0;

    ret = pthread_mutex_init(&g_mux080, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    sp.sched_priority = MUTEX_TEST_LOW_PRIO;
    pthread_attr_setschedparam(&attr, &sp);
    pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);

#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t cpuset;
        (void)memset_s(&cpuset, sizeof(cpu_set_t), 0, sizeof(cpu_set_t));
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
        (VOID)pthread_attr_setaffinity_np(&attr, sizeof(cpu_set_t), &cpuset);
    }
#endif
    ret = pthread_create(&nonOwnerThread, &attr, NonOwnerTask080, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);

    ret = pthread_mutex_lock(&g_mux080);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_THREAD);

    g_mux080Step = 1;
    LOS_TaskDelay(2);

    ICUNIT_GOTO_EQUAL(g_mux080Step, 2, g_mux080Step, EXIT_UNLOCK);

EXIT_UNLOCK:
    pthread_mutex_unlock(&g_mux080);
EXIT_THREAD:
    PosixPthreadDestroy(&attr, nonOwnerThread);
    pthread_mutex_destroy(&g_mux080);
    return LOS_OK;

EXIT_MUTEX:
    pthread_attr_destroy(&attr);
    pthread_mutex_destroy(&g_mux080);
    return LOS_NOK;
}

VOID ItPosixMux080(void)
{
    TEST_ADD_CASE("ItPosixMux080", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
