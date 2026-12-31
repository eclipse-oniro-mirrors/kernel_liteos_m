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


#include "It_posix_queue.h"
#include <time.h>
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
#endif

#define MQ057_MSG_LEN 64
#define MQ057_BLOCK_TICKS 50
#define MQ057_POLL_BOUND 150

static CHAR g_mq057Name[MQUEUE_STANDARD_NAME_LENGTH] = "";
static mqd_t g_mq057Mqds = (mqd_t)-1;
static volatile INT32 g_mq057Ready = 0;
static volatile INT32 g_mq057Done = 0;
static volatile ssize_t g_mq057RecvRet = 0;

static VOID *Mqueue057Receiver(VOID *arg)
{
    CHAR rbuf[MQ057_MSG_LEN];
    struct timespec ts = {0, (long)(MQ057_BLOCK_TICKS * 10 * 1000000)}; /* 10ms/tick, ns */

    (VOID)arg;
    g_mq057Ready = 1;
    g_mq057RecvRet = mq_timedreceive(g_mq057Mqds, rbuf, MQ057_MSG_LEN, NULL, &ts);
    if (g_mq057RecvRet == -1) {
        dprintf("ItPosixQueue057 receiver errno=%d\n", errno);
    }
    g_mq057Done = 1;
    return NULL;
}

/* Summary: mq_open/mq_unlink/mq_close(g_mq057Name); expects OK/-1/(UINTPTR)(mqd_t)-1/..., g_mq057Mqds!=(mqd_t)-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    pthread_t receiver;
    UINT32 i;
    CHAR sbuf[MQ057_MSG_LEN] = {0};
    CHAR rbuf[MQ057_MSG_LEN] = {0};
    mqd_t mqdes2;

    g_mq057Ready = 0;
    g_mq057Done = 0;
    g_mq057RecvRet = 0;

    ret = snprintf_s(g_mq057Name, MQUEUE_STANDARD_NAME_LENGTH, MQUEUE_STANDARD_NAME_LENGTH - 1,
                     "/mq057_%d", LOS_CurTaskIDGet());
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    g_mq057Mqds = mq_open(g_mq057Name, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, NULL);
    ICUNIT_ASSERT_NOT_EQUAL(g_mq057Mqds, (mqd_t)-1, (UINTPTR)g_mq057Mqds);

    ret = pthread_create(&receiver, NULL, Mqueue057Receiver, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)receiver, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    for (i = 0; i < MQ057_POLL_BOUND; i++) {
        if (g_mq057Ready == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_mq057Ready, 1, g_mq057Ready, EXIT_JOIN);
    LOS_TaskDelay(2);

    errno = 0;
    ret = mq_unlink(g_mq057Name);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT_JOIN);
    ICUNIT_GOTO_EQUAL(errno, EINTR, errno, EXIT_JOIN);

    for (i = 0; i < MQ057_POLL_BOUND; i++) {
        if (g_mq057Done == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_mq057Done, 1, g_mq057Done, EXIT_JOIN);
    ICUNIT_GOTO_EQUAL((INT32)g_mq057RecvRet, -1, (INT32)g_mq057RecvRet, EXIT_JOIN);

    ret = pthread_join(receiver, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = mq_close(g_mq057Mqds);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    g_mq057Mqds = (mqd_t)-1;

    errno = 0;
    mqdes2 = mq_open(g_mq057Name, O_RDWR, S_IRUSR | S_IWUSR, NULL);
    ICUNIT_GOTO_EQUAL((UINTPTR)mqdes2, (UINTPTR)(mqd_t)-1, (UINTPTR)mqdes2, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

    mqdes2 = mq_open(g_mq057Name, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, NULL);
    ICUNIT_GOTO_NOT_EQUAL(mqdes2, (mqd_t)-1, (UINTPTR)mqdes2, EXIT);
    (VOID)memset_s(sbuf, sizeof(sbuf), 0xA5, sizeof(sbuf));
    ret = mq_send(mqdes2, sbuf, MQ057_MSG_LEN, 0);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CLOSE2);
    ret = (INT32)mq_receive(mqdes2, rbuf, MQ057_MSG_LEN, NULL);
    ICUNIT_GOTO_EQUAL(ret, MQ057_MSG_LEN, ret, EXIT_CLOSE2);
    ret = mq_close(mqdes2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mq_unlink(g_mq057Name);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT_CLOSE2:
    (VOID)mq_close(mqdes2);
    (VOID)mq_unlink(g_mq057Name);
    goto EXIT;
EXIT_JOIN:
    (VOID)pthread_join(receiver, NULL);
EXIT:
    if (g_mq057Mqds != (mqd_t)-1) {
        (VOID)mq_close(g_mq057Mqds);
        g_mq057Mqds = (mqd_t)-1;
    }
    (VOID)mq_unlink(g_mq057Name);
    return LOS_NOK;
}

VOID ItPosixQueue057(VOID)
{
    TEST_ADD_CASE("ItPosixQueue057", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
