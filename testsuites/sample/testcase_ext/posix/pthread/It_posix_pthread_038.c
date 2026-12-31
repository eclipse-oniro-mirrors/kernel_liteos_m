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

#define PTHREAD038_ARG0 ((void *)0x11)
#define PTHREAD038_ARG1 ((void *)0x22)

static volatile INT32 g_pthread038Count = 0;
static volatile VOID *g_pthread038LastArg = NULL;

static VOID Pthread038Handler(VOID *arg)
{
    g_pthread038Count++;
    g_pthread038LastArg = arg;
}

static VOID *Pthread038Thread(VOID *arg)
{
    (VOID)arg;
    pthread_cleanup_push(Pthread038Handler, PTHREAD038_ARG0);
    pthread_cleanup_pop(0);

    pthread_cleanup_push(Pthread038Handler, PTHREAD038_ARG1);
    pthread_cleanup_pop(1);

    return NULL;
}

/* Summary: pthread_create/pthread_join(&thread); expects OK/(UINTPTR, g_pthread038Count=1. */
static UINT32 Testcase(VOID)
{
    pthread_t thread;
    INT32 ret;

    g_pthread038Count = 0;
    g_pthread038LastArg = NULL;

    ret = pthread_create(&thread, NULL, Pthread038Thread, NULL);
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

    ICUNIT_ASSERT_EQUAL(g_pthread038Count, 1, g_pthread038Count);
    ICUNIT_ASSERT_EQUAL((UINTPTR)g_pthread038LastArg, (UINTPTR)PTHREAD038_ARG1,
                        (UINTPTR)g_pthread038LastArg);

    return LOS_OK;
}

VOID ItPosixPthread038(VOID)
{
    TEST_ADD_CASE("ItPosixPthread038", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
