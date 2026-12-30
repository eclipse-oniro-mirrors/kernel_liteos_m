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

#define PTHREAD040_KEY_VALUE ((void *)0x4040)

static volatile INT32 g_pthread040DtorCount = 0;
static volatile VOID *g_pthread040DtorValue = NULL;

static VOID Pthread040Dtor(VOID *value)
{
    g_pthread040DtorCount++;
    g_pthread040DtorValue = value;
}

static VOID *Pthread040KeyThread(VOID *arg)
{
    pthread_key_t keys[PTHREAD_KEYS_MAX];
    pthread_key_t keyNew;
    VOID *valueGot = NULL;
    INT32 oldType = -1;
    INT32 oldType2 = -1;
    INT32 ret;
    INT32 i;
    INT32 okCount = 0;
    INT32 eagainSeen = 0;

    (VOID)arg;
    for (i = 0; i < PTHREAD_KEYS_MAX; i++) {
        keys[i] = (pthread_key_t)-1;
    }

    ret = pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, &oldType);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_THREAD);
    ICUNIT_GOTO_EQUAL(oldType, PTHREAD_CANCEL_DEFERRED, oldType, EXIT_THREAD);
    ret = pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, &oldType2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_THREAD);
    ICUNIT_GOTO_EQUAL(oldType2, PTHREAD_CANCEL_ASYNCHRONOUS, oldType2, EXIT_THREAD);

    for (i = 0; i <= PTHREAD_KEYS_MAX; i++) {
        if (i < PTHREAD_KEYS_MAX) {
            ret = pthread_key_create(&keys[i], NULL);
            if (ret != 0) {
                break;
            }
            okCount++;
        } else {
            ret = pthread_key_create(&keyNew, NULL);
            if (ret == EAGAIN) {
                eagainSeen = 1;
            }
            break;
        }
    }
    ICUNIT_GOTO_EQUAL(okCount, PTHREAD_KEYS_MAX, okCount, EXIT_THREAD);
    ICUNIT_GOTO_EQUAL(eagainSeen, 1, eagainSeen, EXIT_THREAD);

    pthread_key_t keyDeleted = keys[0];
    ret = pthread_key_delete(keyDeleted);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_THREAD);
    keys[0] = (pthread_key_t)-1;
    ret = pthread_setspecific(keyDeleted, PTHREAD040_KEY_VALUE);
    ICUNIT_GOTO_EQUAL(ret, EAGAIN, ret, EXIT_THREAD);

    ret = pthread_key_create(&keyNew, Pthread040Dtor);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_THREAD);
    ret = pthread_setspecific(keyNew, PTHREAD040_KEY_VALUE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_THREAD);
    valueGot = pthread_getspecific(keyNew);
    ICUNIT_GOTO_EQUAL((UINTPTR)valueGot, (UINTPTR)PTHREAD040_KEY_VALUE, (UINTPTR)valueGot, EXIT_THREAD);
    ret = pthread_key_delete(keyNew);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_THREAD);
    ICUNIT_GOTO_EQUAL(g_pthread040DtorCount, 1, g_pthread040DtorCount, EXIT_THREAD);
    ICUNIT_GOTO_EQUAL((UINTPTR)g_pthread040DtorValue, (UINTPTR)PTHREAD040_KEY_VALUE,
                      (UINTPTR)g_pthread040DtorValue, EXIT_THREAD);

EXIT_THREAD:
    for (i = 0; i < PTHREAD_KEYS_MAX; i++) {
        if (keys[i] != (pthread_key_t)-1) {
            (VOID)pthread_key_delete(keys[i]);
            keys[i] = (pthread_key_t)-1;
        }
    }
    return NULL;
}

/* Summary: pthread_create/pthread_join(&thread); expects OK. */
static UINT32 Testcase(VOID)
{
    pthread_t thread;
    INT32 ret;

    g_pthread040DtorCount = 0;
    g_pthread040DtorValue = NULL;

    ret = pthread_create(&thread, NULL, Pthread040KeyThread, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)thread, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_join(thread, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    return LOS_OK;
}

VOID ItPosixPthread040(VOID)
{
    TEST_ADD_CASE("ItPosixPthread040", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
