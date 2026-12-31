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

#include "It_posix_pthread.h"
#include <semaphore.h>
#include "los_memory.h"
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
extern int pthread_attr_setaffinity_np(pthread_attr_t *attr, size_t cpusetsize, const cpu_set_t *cpuset);
#endif

static pthread_key_t g_pthread044Key;
static sem_t g_pthread044Sem;
static volatile INT32 g_pthread044DtorCount = 0;
static volatile UINT32 g_pthread044Ready = 0;

static VOID Pthread044Dtor(VOID *value)
{
    (VOID)value;
    g_pthread044DtorCount++;
}

static VOID *Pthread044Victim(VOID *arg)
{
    INT32 ret;

    (VOID)arg;
    ret = pthread_key_create(&g_pthread044Key, Pthread044Dtor);
    if (ret != 0) {
        return NULL;
    }
    ret = pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, NULL);
    if (ret != 0) {
        (VOID)pthread_key_delete(g_pthread044Key);
        return NULL;
    }
    ret = pthread_setspecific(g_pthread044Key, (VOID *)0x44);
    if (ret != 0) {
        (VOID)pthread_key_delete(g_pthread044Key);
        return NULL;
    }
    g_pthread044Ready = 1;

    (VOID)sem_wait(&g_pthread044Sem);
    return NULL;
}

static VOID *Pthread044KeyCleaner(VOID *arg)
{
    (VOID)arg;
    (VOID)pthread_key_delete(g_pthread044Key);
    return NULL;
}

/* Summary: pthread_attr_init/pthread_attr_setdetachstate; expects OK, g_pthread044Ready=1. */
static UINT32 Testcase(VOID)
{
    pthread_t victim;
    pthread_t cleaner;
    pthread_attr_t attr;
    INT32 ret;
    UINT32 memUsedBefore;
    UINT32 memUsedAfter;

    g_pthread044DtorCount = 0;
    g_pthread044Ready = 0;

    ret = sem_init(&g_pthread044Sem, 0, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    memUsedBefore = LOS_MemTotalUsedGet(m_aucSysMem0);

#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t cpuset;
        (void)memset_s(&cpuset, sizeof(cpu_set_t), 0, sizeof(cpu_set_t));
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
        (VOID)pthread_attr_setaffinity_np(&attr, sizeof(cpu_set_t), &cpuset);
    }
#endif
    ret = pthread_create(&victim, &attr, Pthread044Victim, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (VOID)pthread_attr_destroy(&attr);

    UINT32 loop = 0;
    while ((g_pthread044Ready == 0) && (loop < 3000)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_pthread044Ready, 1, g_pthread044Ready, EXIT);
    (VOID)LOS_TaskDelay(2);

    ret = pthread_cancel(victim);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    (VOID)LOS_TaskDelay(3); /* 3: ticks */

    memUsedAfter = LOS_MemTotalUsedGet(m_aucSysMem0);
    dprintf("[Pthread044] memUsed before=%u after=%u delta=%d (expect 0), dtorCount=%d (expect 1)\n",
            memUsedBefore, memUsedAfter, (INT32)(memUsedAfter - memUsedBefore), g_pthread044DtorCount);

    ICUNIT_GOTO_EQUAL(memUsedAfter, memUsedBefore, memUsedAfter, EXIT);
    ICUNIT_GOTO_EQUAL(g_pthread044DtorCount, 1, g_pthread044DtorCount, EXIT);

    ret = pthread_create(&cleaner, NULL, Pthread044KeyCleaner, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)cleaner, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_join(cleaner, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (VOID)sem_destroy(&g_pthread044Sem);

    return LOS_OK;

EXIT:
    (VOID)pthread_cancel(victim);
    (VOID)LOS_TaskDelay(2);
    ret = pthread_create(&cleaner, NULL, Pthread044KeyCleaner, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)cleaner, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    if (ret == 0) {
        (VOID)pthread_join(cleaner, NULL);
    }
    (VOID)sem_destroy(&g_pthread044Sem);
    return LOS_OK;
}

VOID ItPosixPthread044(VOID)
{
    TEST_ADD_CASE("ItPosixPthread044", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
