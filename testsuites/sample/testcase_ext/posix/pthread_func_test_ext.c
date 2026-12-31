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

/*
 */

#undef  _XOPEN_SOURCE
#define _XOPEN_SOURCE 600

#include <securec.h>
#include "osTest.h"
#include "pthread.h"
#include "sched.h"

#ifdef LOSCFG_KERNEL_SMP
extern int pthread_attr_setaffinity_np(pthread_attr_t *attr, size_t cpusetsize, const cpu_set_t *cpuset);
#endif


#include "time.h"
#include <unistd.h>
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
#endif

#undef TASK_PRIO_TEST
#define TASK_PRIO_TEST           LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO
#define PTHREAD_TASK_DELAY       10

/* Summary: pthread_condattr_init/pthread_condattr_setpshared; expects OK/ENOSYS, pshared=PTHREAD_PROCESS_PRIV. */
static UINT32 TestPthread018(VOID)
{
    INT32 ret;
    INT32 pshared = -1;
    pthread_condattr_t attr;

    ret = pthread_condattr_init(&attr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_condattr_setpshared(&attr, PTHREAD_PROCESS_PRIVATE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_condattr_getpshared(&attr, &pshared);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(pshared, PTHREAD_PROCESS_PRIVATE, pshared, EXIT);

    ret = pthread_condattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
    ICUNIT_GOTO_EQUAL(ret, ENOSYS, ret, EXIT);

    ret = pthread_condattr_setpshared(NULL, PTHREAD_PROCESS_PRIVATE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_condattr_setpshared(NULL, PTHREAD_PROCESS_SHARED);
    ICUNIT_GOTO_EQUAL(ret, ENOSYS, ret, EXIT);

EXIT:
    ret = pthread_condattr_destroy(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    return LOS_OK;
}

/* Summary: pthread_getschedparam/pthread_self/pthread_getspecific; expects OK/ESRCH/EINVAL/..., policy=SCHED_RR. */
static UINT32 TestPthread019(VOID)
{
    pthread_key_t key = (pthread_key_t)128;
    pthread_t invalidThread;
    struct sched_param schedParam = { 0 };
    void *specific = NULL;
    int policy = 0;
    int oldState = -1;
    int ret;

    invalidThread = (pthread_t)(LOSCFG_BASE_CORE_TSK_LIMIT + 1);
    ret = pthread_getschedparam(invalidThread, &policy, &schedParam);
    ICUNIT_GOTO_EQUAL(ret, ESRCH, ret, EXIT);

    ret = pthread_getschedparam(pthread_self(), NULL, &schedParam);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_getschedparam(pthread_self(), &policy, &schedParam);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(policy, SCHED_RR, policy, EXIT);

    specific = pthread_getspecific((pthread_key_t)200);
    ICUNIT_GOTO_EQUAL((UINTPTR)specific, (UINTPTR)NULL, 0, EXIT);

    specific = pthread_getspecific((pthread_key_t)99);
    ICUNIT_GOTO_EQUAL((UINTPTR)specific, (UINTPTR)NULL, 0, EXIT);

    ret = pthread_key_delete((pthread_key_t)200);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_key_create(&key, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_key_delete(key);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_key_delete(key);
    ICUNIT_GOTO_EQUAL(ret, EAGAIN, ret, EXIT);

    ret = pthread_setcancelstate(5, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &oldState);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(oldState, PTHREAD_CANCEL_ENABLE, oldState, EXIT);
    ret = pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, &oldState);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(oldState, PTHREAD_CANCEL_DISABLE, oldState, EXIT);

    return LOS_OK;

EXIT:
    (VOID)pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
    (VOID)pthread_key_delete(key);
    return LOS_NOK;
}

void PosixTestCaseExt(void)
{
    TEST_ADD_CASE("ItLosTestPthread018", TestPthread018, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
    TEST_ADD_CASE("ItLosTestPthread019", TestPthread019, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
    return;
}

static void *PosixTestThreadExt(void *arg)
{
    PosixTestCaseExt();
    return NULL;
}

int PthreadFuncTestSuiteExt(void)
{
    pthread_attr_t attr;
    pthread_t newTh;
    struct sched_param schedParam = { 0 };
    UINT32 ret;

    ret = pthread_attr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_setstacksize(&attr, OS_TSK_TEST_STACK_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    schedParam.sched_priority = TASK_PRIO_TEST;
    ret = pthread_attr_setschedparam(&attr, &schedParam);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_create(&newTh, &attr, PosixTestThreadExt, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    pthread_join(newTh, NULL);
    return LOS_OK;
}
