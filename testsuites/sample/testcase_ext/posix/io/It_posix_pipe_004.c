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

#include "It_posix_io.h"
#include <pthread.h>
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
#endif

#define PIPE004_BUF_LEN       64
#define PIPE004_WRITER_DELAY  10
#define PIPE004_POLL_LIMIT    100

static INT32 g_pipe004Fds[2] = {-1, -1};
static volatile INT32 g_pipe004Ready = 0;
static CHAR g_pipe004Wbuf[PIPE004_BUF_LEN];

static VOID *Pipe004Writer(VOID *arg)
{
    ssize_t ret;
    UINT32 i;

    (VOID)arg;
    for (i = 0; i < PIPE004_POLL_LIMIT; i++) {
        if (g_pipe004Ready == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }

    LOS_TaskDelay(PIPE004_WRITER_DELAY);

    ret = write(g_pipe004Fds[1], g_pipe004Wbuf, PIPE004_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE004_BUF_LEN, ret, EXIT);

EXIT:
    return NULL;
}

/* Summary: close(g_pipe004Fds[0]); expects OK/(ssize_t)PIPE004_BUF_LEN, ret32=0. */
static UINT32 Testcase(VOID)
{
    CHAR rbuf[PIPE004_BUF_LEN] = {0};
    pthread_t writerThread;
    UINT64 tickStart;
    UINT64 tickEnd;
    UINT32 i;
    ssize_t ret;
    INT32 ret32;

    g_pipe004Ready = 0;
    g_pipe004Fds[0] = -1;
    g_pipe004Fds[1] = -1;
    for (i = 0; i < PIPE004_BUF_LEN; i++) {
        g_pipe004Wbuf[i] = (CHAR)(i & 0xFF);
    }

    ret32 = pipe(g_pipe004Fds);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT);

    ret32 = pthread_create(&writerThread, NULL, Pipe004Writer, NULL);
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        (void)sched_setaffinity((pid_t)(UINTPTR)writerThread, sizeof(cpu_set_t), &inheritCpuset);
    }
#endif
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE);

    g_pipe004Ready = 1;
    tickStart = LOS_TickCountGet();
    ret = read(g_pipe004Fds[0], rbuf, PIPE004_BUF_LEN);
    tickEnd = LOS_TickCountGet();

    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE004_BUF_LEN, ret, EXIT_JOIN);
    ICUNIT_GOTO_EQUAL(memcmp(rbuf, g_pipe004Wbuf, PIPE004_BUF_LEN), 0, rbuf[0], EXIT_JOIN);

    ICUNIT_GOTO_EQUAL((tickEnd - tickStart) >= (UINT64)(PIPE004_WRITER_DELAY - 1), TRUE,
                      (UINT32)(tickEnd - tickStart), EXIT_JOIN);

    (VOID)pthread_join(writerThread, NULL);
    (VOID)close(g_pipe004Fds[0]);
    (VOID)close(g_pipe004Fds[1]);
    return LOS_OK;

EXIT_JOIN:
    (VOID)pthread_join(writerThread, NULL);
EXIT_CLOSE:
    (VOID)close(g_pipe004Fds[0]);
    (VOID)close(g_pipe004Fds[1]);
EXIT:
    return LOS_NOK;
}

VOID ItPosixPipe004(VOID)
{
    TEST_ADD_CASE("ItPosixPipe004", Testcase, TEST_LIB, TEST_FN_FS_VFS, TEST_LEVEL0, TEST_FUNCTION);
}
