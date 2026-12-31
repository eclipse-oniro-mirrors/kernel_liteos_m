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


#include "It_posix_signal.h"
#include <pthread.h>
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
#endif

static volatile INT32 g_sig097Ready = 0;
static volatile INT32 g_sig097Done = 0;
static volatile INT32 g_sig097WaitRet = -1;
static volatile INT32 g_sig097SigNo = 0;

static VOID Sig097Handler(INT32 sig)
{
    (VOID)sig;
}

static VOID *Sig097Waiter(VOID *arg)
{
    sigset_t set;
    INT32 sig = 0;

    (VOID)arg;
    (VOID)signal(SIGUSR2, Sig097Handler);

    (VOID)sigemptyset(&set);
    (VOID)sigaddset(&set, SIGUSR2);

    g_sig097Ready = 1;
    g_sig097WaitRet = sigwait(&set, &sig);
    g_sig097SigNo = sig;
    g_sig097Done = 1;
    return NULL;
}

/* Summary: pthread_create/pthread_join(&waiterThread); expects OK, g_sig097Ready=1. */
static UINT32 Testcase(VOID)
{
    pthread_t waiterThread;
    INT32 ret;
    UINT32 i;

    g_sig097Ready = 0;
    g_sig097Done = 0;
    g_sig097WaitRet = -1;
    g_sig097SigNo = 0;

    ret = pthread_create(&waiterThread, NULL, Sig097Waiter, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)waiterThread, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    for (i = 0; i < 100; i++) { /* 100: poll bound */
        if (g_sig097Ready == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_sig097Ready, 1, g_sig097Ready, EXIT_JOIN);
    LOS_TaskDelay(2);

    ret = kill((pid_t)(UINTPTR)waiterThread, SIGUSR2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

    ret = pthread_join(waiterThread, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ICUNIT_GOTO_EQUAL(g_sig097WaitRet, 0, g_sig097WaitRet, EXIT);
    ICUNIT_GOTO_EQUAL(g_sig097SigNo, SIGUSR2, g_sig097SigNo, EXIT);
    ICUNIT_GOTO_EQUAL(g_sig097Done, 1, g_sig097Done, EXIT);
    return LOS_OK;
EXIT_JOIN:
    (VOID)pthread_join(waiterThread, NULL);
EXIT:
    return LOS_NOK;
}

VOID ItPosixSignal097(VOID)
{
    TEST_ADD_CASE("ItPosixSignal097", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
