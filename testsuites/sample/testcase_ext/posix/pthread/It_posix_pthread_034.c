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
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
#endif

#define COND034_POLL_LIMIT 100

static pthread_cond_t g_cond034 = PTHREAD_COND_INITIALIZER;
static pthread_mutex_t g_mtx034;
static volatile INT32 g_cond034Ready = 0;

static VOID *Pthread034Signaler(VOID *arg)
{
    int ret;
    UINT32 i;

    (VOID)arg;
    for (i = 0; i < COND034_POLL_LIMIT; i++) {
        if (g_cond034Ready == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }

    ret = pthread_mutex_lock(&g_mtx034);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_cond_signal(&g_cond034);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_UNLOCK);

EXIT_UNLOCK:
    (VOID)pthread_mutex_unlock(&g_mtx034);
EXIT:
    return NULL;
}

/* Summary: pthread_mutex_init/pthread_create/pthread_cond_init/pthread_mutex_lock(&g_mtx034); expects OK. */
static UINT32 Testcase(VOID)
{
    pthread_t signalerThread;
    int ret;

    g_cond034Ready = 0;

    ret = pthread_mutex_init(&g_mtx034, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_create(&signalerThread, NULL, Pthread034Signaler, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)signalerThread, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MTX);

    ret = pthread_mutex_lock(&g_mtx034);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

    g_cond034Ready = 1;
    ret = pthread_cond_wait(&g_cond034, &g_mtx034);

    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_UNLOCK);

    ret = pthread_mutex_unlock(&g_mtx034);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

    (VOID)pthread_join(signalerThread, NULL);
    (VOID)pthread_cond_destroy(&g_cond034);
    (VOID)pthread_mutex_destroy(&g_mtx034);
    return LOS_OK;

EXIT_UNLOCK:
    (VOID)pthread_mutex_unlock(&g_mtx034);
EXIT_JOIN:
    (VOID)pthread_join(signalerThread, NULL);
    (VOID)pthread_cond_destroy(&g_cond034);
    (VOID)pthread_mutex_destroy(&g_mtx034);
    return LOS_OK;

EXIT_MTX:
    (VOID)pthread_mutex_destroy(&g_mtx034);
    return LOS_NOK;
}

VOID ItPosixPthread034(VOID)
{
    TEST_ADD_CASE("ItPosixPthread034", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
