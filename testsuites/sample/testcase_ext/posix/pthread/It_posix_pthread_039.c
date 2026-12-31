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

#define PTHREAD039_LOOP_MAX 200

static VOID *Pthread039Target(VOID *arg)
{
    INT32 i;

    (VOID)arg;
    for (i = 0; i < PTHREAD039_LOOP_MAX; i++) {
        pthread_testcancel();
        LOS_TaskDelay(1);
    }
    return (VOID *)0x99;
}

/* Summary: pthread_create/pthread_cancel/pthread_join(&thread); expects OK/(UINTPTR)PTHREAD_CANCELED. */
static UINT32 Testcase(VOID)
{
    pthread_t thread;
    VOID *retval = NULL;
    INT32 ret;
    INT32 joined = 0;

    ret = pthread_create(&thread, NULL, Pthread039Target, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)thread, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    LOS_TaskDelay(2);

    ret = pthread_cancel(thread);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_join(thread, &retval);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    joined = 1;
    ICUNIT_GOTO_EQUAL((UINTPTR)retval, (UINTPTR)PTHREAD_CANCELED, (UINTPTR)retval, EXIT_NOJOIN);

    return LOS_OK;
EXIT_NOJOIN:
    return LOS_NOK;
EXIT:
    if (joined == 0) {
        (VOID)pthread_join(thread, NULL);
    }
    return LOS_NOK;
}

VOID ItPosixPthread039(VOID)
{
    TEST_ADD_CASE("ItPosixPthread039", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
