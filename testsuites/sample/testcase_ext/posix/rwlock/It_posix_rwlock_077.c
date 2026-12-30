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

#include "It_posix_rwlock.h"
#include "time.h"
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
extern int pthread_attr_setaffinity_np(pthread_attr_t *attr, size_t cpusetsize, const cpu_set_t *cpuset);
#endif

#define RWLOCK077_HOLD_DELAY  20
#define RWLOCK077_POLL_LIMIT  100
#define RWLOCK077_TIMEOUT_SEC 2

static pthread_rwlock_t g_rwl077;
static volatile INT32 g_rwl077Ready = 0;

static VOID *Rwlock077Writer(VOID *arg)
{
    int ret;

    (VOID)arg;
    ret = pthread_rwlock_wrlock(&g_rwl077);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    g_rwl077Ready = 1;
    LOS_TaskDelay(RWLOCK077_HOLD_DELAY);

    ret = pthread_rwlock_unlock(&g_rwl077);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
EXIT:
    return NULL;
}

/* Summary: pthread_rwlock_init/pthread_attr_init/pthread_attr_setschedparam(&g_rwl077); expects OK, g_rwl077Ready=1. */
static UINT32 Testcase(VOID)
{
    pthread_t writerThread;
    pthread_attr_t writerAttr;
    struct sched_param sp;
    struct timespec ts;
    UINT32 i;
    int ret;

    g_rwl077Ready = 0;

    ret = pthread_rwlock_init(&g_rwl077, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_init(&writerAttr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    sp.sched_priority = RWLOCK_TEST_HIGH_PRIO;
    (VOID)pthread_attr_setschedparam(&writerAttr, &sp);
    (VOID)pthread_attr_setinheritsched(&writerAttr, PTHREAD_EXPLICIT_SCHED);

#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t cpuset;
        (void)memset_s(&cpuset, sizeof(cpu_set_t), 0, sizeof(cpu_set_t));
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
        (VOID)pthread_attr_setaffinity_np(&writerAttr, sizeof(cpu_set_t), &cpuset);
    }
#endif
    ret = pthread_create(&writerThread, &writerAttr, Rwlock077Writer, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    for (i = 0; i < RWLOCK077_POLL_LIMIT; i++) {
        if (g_rwl077Ready == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_rwl077Ready, 1, g_rwl077Ready, EXIT_JOIN);

    (VOID)clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += RWLOCK077_TIMEOUT_SEC;

    ret = pthread_rwlock_timedrdlock(&g_rwl077, &ts);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

    ret = pthread_rwlock_unlock(&g_rwl077);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

EXIT_JOIN:
    (VOID)pthread_join(writerThread, NULL);
    (VOID)pthread_attr_destroy(&writerAttr);
    (VOID)pthread_rwlock_destroy(&g_rwl077);
    return LOS_OK;

EXIT_ATTR:
    (VOID)pthread_attr_destroy(&writerAttr);
    (VOID)pthread_rwlock_destroy(&g_rwl077);
    return LOS_NOK;
}

VOID ItPosixRwlock077(VOID)
{
    TEST_ADD_CASE("ItPosixRwlock077", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
