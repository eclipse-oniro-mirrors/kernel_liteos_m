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
#include <errno.h>
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
#endif

#define SCHED035_POLL_LIMIT 100
#define SCHED035_PRIO_LOWEST 31
#define SCHED035_PRIO_INVALID 32

static volatile INT32 g_sched035Go = 0;

static VOID *Pthread035Worker(VOID *arg)
{
    UINT32 i;

    (VOID)arg;
    for (i = 0; i < SCHED035_POLL_LIMIT; i++) {
        if (g_sched035Go == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    return NULL;
}

/* Summary: pthread_create/pthread_setschedparam/pthread_getschedparam; expects OK/ENOTSUP/EINVAL, maxPrio=0. */
static UINT32 Testcase(VOID)
{
    pthread_t workerThread;
    struct sched_param sp;
    int curPolicy;
    int maxPrio;
    int ret;

    g_sched035Go = 0;

    ret = pthread_create(&workerThread, NULL, Pthread035Worker, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)workerThread, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    sp.sched_priority = LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO;
    ret = pthread_setschedparam(workerThread, -1, &sp);
    ICUNIT_GOTO_EQUAL(ret, ENOTSUP, ret, EXIT_JOIN);
    ret = pthread_setschedparam(workerThread, SCHED_FIFO, &sp);
    ICUNIT_GOTO_EQUAL(ret, ENOTSUP, ret, EXIT_JOIN);

    sp.sched_priority = -1;
    ret = pthread_setschedparam(workerThread, SCHED_RR, &sp);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_JOIN);
    sp.sched_priority = SCHED035_PRIO_LOWEST;
    ret = pthread_setschedparam(workerThread, SCHED_RR, &sp);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_JOIN);
    sp.sched_priority = SCHED035_PRIO_INVALID;
    ret = pthread_setschedparam(workerThread, SCHED_RR, &sp);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_JOIN);

    ret = pthread_setschedparam(workerThread, SCHED_RR, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_JOIN);

    maxPrio = sched_get_priority_max(SCHED_RR);
    ICUNIT_GOTO_EQUAL(maxPrio, 0, maxPrio, EXIT_JOIN);
    sp.sched_priority = maxPrio;
    ret = pthread_setschedparam(workerThread, SCHED_RR, &sp);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);
    ret = pthread_getschedparam(workerThread, &curPolicy, &sp);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);
    ICUNIT_GOTO_EQUAL(curPolicy, SCHED_RR, curPolicy, EXIT_JOIN);
    ICUNIT_GOTO_EQUAL(sp.sched_priority, maxPrio, sp.sched_priority, EXIT_JOIN);

    sp.sched_priority = LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO;
    ret = pthread_setschedparam(workerThread, SCHED_RR, &sp);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

    ret = pthread_setschedprio(workerThread, -1);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_JOIN);
    ret = pthread_setschedprio(workerThread, SCHED035_PRIO_INVALID);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_JOIN);

    ret = pthread_setschedprio(workerThread, SCHED035_PRIO_LOWEST);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

    ret = pthread_setschedprio(workerThread, LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

EXIT_JOIN:
    g_sched035Go = 1;
    (VOID)pthread_join(workerThread, NULL);
    return LOS_OK;
}

VOID ItPosixPthread035(VOID)
{
    TEST_ADD_CASE("ItPosixPthread035", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
