/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#include <time.h>
#include <semaphore.h>
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
#endif

#define NANO_S 1000000000

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixSemaphoreFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixSemaphore, PosixSemaphoreFuncTestSuite);

static sem_t g_semParam004;

static volatile int g_semParam004Ready = 0;

static volatile int g_semParam004Done = 0;

static volatile int g_semParam004WaitRet = -1;

static void *SemParam004Waiter(void *arg)
{
    (void)arg;
    g_semParam004Ready = 1;
    g_semParam004WaitRet = sem_wait(&g_semParam004);
    g_semParam004Done = 1;
    return NULL;
}

static volatile int g_semParam005Ready = 0;

static volatile int g_semParam005Posted = 0;

static void *SemParam005Poster(void *arg)
{
    int i;
    (void)arg;
    for (i = 0; i < 100; i++) { /* 100: poll bound */
        if (g_semParam005Ready == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    LOS_TaskDelay(2);
    (VOID)sem_post((sem_t *)arg);
    g_semParam005Posted = 1;
    return NULL;
}

/* @brief Tests testIpcSem_Named001. */
LITE_TEST_CASE(PosixSemaphoreFuncTestSuite, testIpcSem_Named001, Function | MediumTest | Level1)
{
    sem_t *ret = sem_open("test_sem_named", O_CREAT, 0644, 1); /* 0644: mode, 1: value */
    ICUNIT_ASSERT_EQUAL(ret, SEM_FAILED, (UINTPTR)ret);
    ICUNIT_ASSERT_EQUAL(errno, ENOSYS, errno);

    int rc = sem_close(ret);
    ICUNIT_ASSERT_EQUAL(rc, -1, rc);
    ICUNIT_ASSERT_EQUAL(errno, ENOSYS, errno);

    rc = sem_unlink("test_sem_named");
    ICUNIT_ASSERT_EQUAL(rc, -1, rc);
    ICUNIT_ASSERT_EQUAL(errno, ENOSYS, errno);

    return 0;
}

/* @brief Tests testIpcSemParam001. */
LITE_TEST_CASE(PosixSemaphoreFuncTestSuite, testIpcSemParam001, Function | MediumTest | Level2)
{
    sem_t sem = {0};
    int val = -1;
    int ret;

    errno = 0;
    ret = sem_wait(NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    ret = sem_post(NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    ret = sem_trywait(NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    ret = sem_getvalue(NULL, &val);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    ret = sem_getvalue((sem_t *)&sem, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    ret = sem_destroy(NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    ret = sem_destroy(&sem);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    return 0;
}

/* @brief Tests testIpcSemParam002. */
LITE_TEST_CASE(PosixSemaphoreFuncTestSuite, testIpcSemParam002, Function | MediumTest | Level2)
{
    sem_t semPool[LOSCFG_BASE_IPC_SEM_LIMIT + 1];
    int created = 0;
    int ret;
    int i;

    for (i = 0; i < LOSCFG_BASE_IPC_SEM_LIMIT + 1; i++) {
        ret = sem_init(&semPool[i], 0, 1);
        if (ret != 0) {
            break;
        }
        created++;
    }
    ICUNIT_GOTO_NOT_EQUAL(created, 0, created, EXIT);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOSPC, errno, EXIT);

    for (i = 0; i < created; i++) {
        ret = sem_destroy(&semPool[i]);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }
    created = 0;

    sem_t semNew;
    ret = sem_init(&semNew, 0, 1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = sem_destroy(&semNew);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return 0;
EXIT:
    for (i = 0; i < created; i++) {
        (VOID)sem_destroy(&semPool[i]);
    }
    return LOS_NOK;
}

/* @brief Tests testIpcSemParam003. */
LITE_TEST_CASE(PosixSemaphoreFuncTestSuite, testIpcSemParam003, Function | MediumTest | Level2)
{
    sem_t sem;
    int ret;

    ret = sem_init(&sem, 0, OS_SEM_COUNTING_MAX_COUNT - 1);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = sem_post(&sem);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    errno = 0;
    ret = sem_post(&sem);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOMEM, errno, EXIT);

    ret = sem_destroy(&sem);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return 0;
EXIT:
    (VOID)sem_destroy(&sem);
    return LOS_NOK;
}

/* @brief Tests testIpcSemParam004. */
LITE_TEST_CASE(PosixSemaphoreFuncTestSuite, testIpcSemParam004, Function | MediumTest | Level2)
{
    pthread_t waiter;
    int ret;
    int i;

    g_semParam004Ready = 0;
    g_semParam004Done = 0;
    g_semParam004WaitRet = -1;

    ret = sem_init(&g_semParam004, 0, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_create(&waiter, NULL, SemParam004Waiter, NULL);
#ifdef LOSCFG_KERNEL_SMP
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t cpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
        (void)sched_setaffinity((pid_t)waiter, sizeof(cpu_set_t), &cpuset);
    }
#endif
#endif
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_SEM);

    for (i = 0; i < 100; i++) { /* 100: poll bound */
        if (g_semParam004Ready == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_semParam004Ready, 1, g_semParam004Ready, EXIT_JOIN);

    errno = 0;
    ret = sem_destroy(&g_semParam004);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT_JOIN);
    ICUNIT_GOTO_EQUAL(errno, EBUSY, errno, EXIT_JOIN);

    ret = sem_post(&g_semParam004);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);
    for (i = 0; i < 100; i++) { /* 100: poll bound */
        if (g_semParam004Done == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_semParam004Done, 1, g_semParam004Done, EXIT_JOIN);
    ICUNIT_GOTO_EQUAL(g_semParam004WaitRet, 0, g_semParam004WaitRet, EXIT_JOIN);

    ret = pthread_join(waiter, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_SEM);

    ret = sem_destroy(&g_semParam004);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_SEM);
    return 0;
EXIT_JOIN:
    (VOID)sem_post(&g_semParam004);
    (VOID)pthread_join(waiter, NULL);
EXIT_SEM:
    (VOID)sem_destroy(&g_semParam004);
    return LOS_NOK;
}

/* @brief Tests testIpcSemParam005. */
LITE_TEST_CASE(PosixSemaphoreFuncTestSuite, testIpcSemParam005, Function | MediumTest | Level1)
{
    sem_t sem;
    struct timespec ts = {0};
    struct timespec tsNow = {0};
    pthread_t poster;
    int val = -1;
    int handleSave;
    int ret;
    int i;

    g_semParam005Ready = 0;
    g_semParam005Posted = 0;

    ret = sem_init(&sem, 0, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    LOS_TaskLock();
    errno = 0;
    ret = sem_wait(&sem);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT_UNLOCK);
    ICUNIT_GOTO_EQUAL(errno, EPERM, errno, EXIT_UNLOCK);

    errno = 0;
    ret = sem_trywait(&sem);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT_UNLOCK);
    ICUNIT_GOTO_EQUAL(errno, EPERM, errno, EXIT_UNLOCK);
    LOS_TaskUnlock();

    errno = 0;
    ret = sem_trywait(&sem);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    handleSave = sem.__val[1];
    sem.__val[1] = -1;
    errno = 0;
    ret = sem_getvalue(&sem, &val);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);
    sem.__val[1] = handleSave;

    ret = pthread_create(&poster, NULL, SemParam005Poster, &sem);
#ifdef LOSCFG_KERNEL_SMP
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t cpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &cpuset);
        (void)sched_setaffinity((pid_t)poster, sizeof(cpu_set_t), &cpuset);
    }
#endif
#endif
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (VOID)clock_gettime(CLOCK_REALTIME, &tsNow);
    ts.tv_sec = tsNow.tv_sec + 500 * 24 * 3600;
    ts.tv_nsec = tsNow.tv_nsec;
    g_semParam005Ready = 1;
    ret = sem_timedwait(&sem, &ts);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_JOIN);

    for (i = 0; i < 100; i++) { /* 100: poll bound */
        if (g_semParam005Posted == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_semParam005Posted, 1, g_semParam005Posted, EXIT_JOIN);
    ret = pthread_join(poster, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = sem_destroy(&sem);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return 0;
EXIT_JOIN:
    (VOID)sem_post(&sem);
    (VOID)pthread_join(poster, NULL);
    goto EXIT;
EXIT_UNLOCK:
    LOS_TaskUnlock();
EXIT:
    (VOID)sem_destroy(&sem);
    return LOS_NOK;
}

void PosixSemaphoreFuncTestExt(void)
{
    RUN_ONE_TESTCASE_M(testIpcSem_Named001, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testIpcSemParam001, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testIpcSemParam002, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testIpcSemParam003, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testIpcSemParam004, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testIpcSemParam005, TEST_FN_COMPAT_POSIX);
    return;
}
