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

static pthread_mutex_t g_mux053;
static volatile int g_mux053Step = 0;

static VOID *PrioInheritLowTask(VOID *arg)
{
    int ret;
    UINT16 prio;

    ret = pthread_mutex_lock(&g_mux053);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    g_mux053Step = 1;
    LOS_TaskDelay(20);

    prio = LOS_TaskPriGet(LOS_CurTaskIDGet());
    ICUNIT_GOTO_EQUAL(prio, MUTEX_TEST_HIGH_PRIO, prio, EXIT_UNLOCK);

    g_mux053Step = 3;

EXIT_UNLOCK:
    pthread_mutex_unlock(&g_mux053);
EXIT:
    return NULL;
}

static VOID *PrioInheritHighTask(VOID *arg)
{
    int ret;

    while (g_mux053Step < 1) {
        LOS_TaskDelay(1);
    }

    ret = pthread_mutex_lock(&g_mux053);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    g_mux053Step = 4;

EXIT:
    pthread_mutex_unlock(&g_mux053);
    return NULL;
}

/* Summary: pthread_mutexattr_init/pthread_mutexattr_setprotocol/pthread_mutex_init(&mattr); expects OK. */
static UINT32 Testcase(VOID)
{
    int ret;
    pthread_t lowThread, highThread;
    pthread_attr_t lowAttr, highAttr;
    pthread_mutexattr_t mattr;

    g_mux053Step = 0;

    ret = pthread_mutexattr_init(&mattr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_mutexattr_setprotocol(&mattr, PTHREAD_PRIO_INHERIT);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_mutex_init(&g_mux053, &mattr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    ret = PosixPthreadInit(&lowAttr, MUTEX_TEST_LOW_PRIO);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);

    ret = PosixPthreadInit(&highAttr, MUTEX_TEST_HIGH_PRIO);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_LOW_ATTR);

    ret = pthread_create(&lowThread, &lowAttr, PrioInheritLowTask, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_HIGH_ATTR);

    LOS_TaskDelay(1);

    ret = pthread_create(&highThread, &highAttr, PrioInheritHighTask, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_HIGH_ATTR);

    PosixPthreadDestroy(&highAttr, highThread);
    PosixPthreadDestroy(&lowAttr, lowThread);

    pthread_mutex_destroy(&g_mux053);
    pthread_mutexattr_destroy(&mattr);
    return LOS_OK;

EXIT_HIGH_ATTR:
    pthread_attr_destroy(&highAttr);
EXIT_LOW_ATTR:
    pthread_attr_destroy(&lowAttr);
EXIT_MUTEX:
    pthread_mutex_destroy(&g_mux053);
EXIT_ATTR:
    pthread_mutexattr_destroy(&mattr);
    return LOS_NOK;
}

VOID ItPosixMux053(void)
{
    TEST_ADD_CASE("ItPosixMux053", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
