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


#include "It_posix_pthread.h"
#include <semaphore.h>
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
extern int pthread_attr_setaffinity_np(pthread_attr_t *attr, size_t cpusetsize, const cpu_set_t *cpuset);
#endif

static sem_t g_sem036;

static VOID *Pthread036Blocker(VOID *arg)
{
    (VOID)arg;
    (VOID)sem_wait(&g_sem036);
    return NULL;
}

/* Summary: pthread_attr_init/pthread_attr_setstacksize/pthread_attr_setaffinity_np(&attr); expects OK/1, created!=0. */
static UINT32 Testcase(VOID)
{
    pthread_t tids[LOSCFG_BASE_CORE_TSK_LIMIT];
    pthread_attr_t attr;
    INT32 created = 0;
    INT32 failRet = 0;
    INT32 ret;
    INT32 i;

    ret = sem_init(&g_sem036, 0, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_attr_setstacksize(&attr, 0x800); /* 0x800: 2KB minimal stack */
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    for (i = 0; i < LOSCFG_BASE_CORE_TSK_LIMIT; i++) {
#ifdef LOSCFG_KERNEL_SMP
        {
            cpu_set_t cpuset;
            (void)memset_s(&cpuset, sizeof(cpu_set_t), 0, sizeof(cpu_set_t));
            (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
            (VOID)pthread_attr_setaffinity_np(&attr, sizeof(cpu_set_t), &cpuset);
        }
#endif
        ret = pthread_create(&tids[i], &attr, Pthread036Blocker, NULL);
        if (ret != 0) {
            failRet = ret;
            break;
        }
        created++;
    }
    ICUNIT_GOTO_NOT_EQUAL(created, 0, created, EXIT);
    ICUNIT_GOTO_EQUAL((failRet == ENOSPC || failRet == ENOMEM), 1, failRet, EXIT);

    for (i = 0; i < created; i++) {
        (VOID)sem_post(&g_sem036);
    }
    for (i = 0; i < created; i++) {
        ret = pthread_join(tids[i], NULL);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }
    created = 0;

    pthread_t tidNew;
    ret = pthread_create(&tidNew, NULL, Pthread036Blocker, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)tidNew, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (VOID)sem_post(&g_sem036);
    ret = pthread_join(tidNew, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_attr_destroy(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = sem_destroy(&g_sem036);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    for (i = 0; i < created; i++) {
        (VOID)sem_post(&g_sem036);
        (VOID)pthread_join(tids[i], NULL);
    }
    (VOID)sem_destroy(&g_sem036);
    return LOS_NOK;
}

VOID ItPosixPthread036(VOID)
{
    TEST_ADD_CASE("ItPosixPthread036", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
