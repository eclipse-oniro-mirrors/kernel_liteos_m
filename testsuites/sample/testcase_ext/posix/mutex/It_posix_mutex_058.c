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

static pthread_mutex_t g_mux058;
static volatile int g_mux058Step = 0;
static volatile int g_mux058MidRanBeforeUnlock = 0;

static VOID *PrioProtectSchedMidTask(VOID *arg)
{
    if (g_mux058Step < 2) {
        g_mux058MidRanBeforeUnlock = 1;
    }
    return NULL;
}

static VOID *PrioProtectSchedLowTask(VOID *arg)
{
    int ret;
    UINT16 prio;

    ret = pthread_mutex_lock(&g_mux058);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    prio = LOS_TaskPriGet(LOS_CurTaskIDGet());
    ICUNIT_GOTO_EQUAL(prio, MUTEX_TEST_HIGH_PRIO, prio, EXIT_UNLOCK);

    g_mux058Step = 1;
    LOS_TaskDelay(1);

    g_mux058Step = 2;
    pthread_mutex_unlock(&g_mux058);
    LOS_TaskDelay(1);

    ICUNIT_GOTO_EQUAL(g_mux058MidRanBeforeUnlock, 0, g_mux058MidRanBeforeUnlock, EXIT);

    prio = LOS_TaskPriGet(LOS_CurTaskIDGet());
    ICUNIT_GOTO_EQUAL(prio, MUTEX_TEST_LOW_PRIO, prio, EXIT);

EXIT:
    return NULL;

EXIT_UNLOCK:
    pthread_mutex_unlock(&g_mux058);
    goto EXIT;
}

/* Summary: pthread_mutexattr_init/pthread_mutexattr_setprotocol/pthread_mutexattr_setprioceiling; expects OK. */
static UINT32 Testcase(VOID)
{
    int ret;
    pthread_t lowThread, midThread;
    pthread_attr_t lowAttr, midAttr;
    pthread_mutexattr_t mattr;

    g_mux058Step = 0;
    g_mux058MidRanBeforeUnlock = 0;

    ret = pthread_mutexattr_init(&mattr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_mutexattr_setprotocol(&mattr, PTHREAD_PRIO_PROTECT);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_mutexattr_setprioceiling(&mattr, MUTEX_TEST_HIGH_PRIO);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_mutex_init(&g_mux058, &mattr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    ret = PosixPthreadInit(&lowAttr, MUTEX_TEST_LOW_PRIO);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);
    ret = PosixPthreadInit(&midAttr, MUTEX_TEST_DEFAULT_PRIO);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_LOW_ATTR);

    ret = pthread_create(&lowThread, &lowAttr, PrioProtectSchedLowTask, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MID_ATTR);

    LOS_TaskDelay(1);

    ret = pthread_create(&midThread, &midAttr, PrioProtectSchedMidTask, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MID_ATTR);

    PosixPthreadDestroy(&midAttr, midThread);
    PosixPthreadDestroy(&lowAttr, lowThread);

    pthread_mutex_destroy(&g_mux058);
    pthread_mutexattr_destroy(&mattr);
    return LOS_OK;

EXIT_MID_ATTR:
    pthread_attr_destroy(&midAttr);
EXIT_LOW_ATTR:
    pthread_attr_destroy(&lowAttr);
EXIT_MUTEX:
    pthread_mutex_destroy(&g_mux058);
EXIT_ATTR:
    pthread_mutexattr_destroy(&mattr);
    return LOS_NOK;
}

VOID ItPosixMux058(void)
{
    TEST_ADD_CASE("ItPosixMux058", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
