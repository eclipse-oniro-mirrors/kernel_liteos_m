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


#include "It_posix_io.h"
#include <pthread.h>
#include <fcntl.h>
#include "los_task.h"
#ifdef LOSCFG_KERNEL_SMP
#include <sched.h>
extern int sched_getaffinity(pid_t, size_t, cpu_set_t *);
extern int sched_setaffinity(pid_t, size_t, const cpu_set_t *);
#endif

#define PIPE016_WR_LEN 2048 /* 2048: writer total, fills 1024 buffer then blocks */
#define PIPE016_WR_PRIO 20  /* 20: higher than test task(25), writer blocks first */
#define PIPE016_POLL_LIMIT 100 /* 100: poll ticks for writer exit */

static CHAR g_pipe016Wbuf[PIPE016_WR_LEN];
static CHAR g_pipe016Rbuf[PIPE016_WR_LEN];
static INT32 g_pipe016Fds[2] = {-1, -1}; /* 2: pipe fd pair */
static volatile INT32 g_pipe016WriterDone = 0;

static VOID Pipe016WriterTask(UINT32 arg)
{
    (VOID)arg;
    ssize_t ret = write(g_pipe016Fds[1], g_pipe016Wbuf, PIPE016_WR_LEN);
    ICUNIT_ASSERT_EQUAL_VOID(ret, (ssize_t)PIPE016_WR_LEN, ret);
    g_pipe016WriterDone = 1;
}

/* Summary: close(g_pipe016Fds[0]); expects OK, nread=(ssize_t)PIPE016_WR_LE. */
static UINT32 Testcase(VOID)
{
    UINT32 tid;
    UINT32 ret;
    UINT32 i;
    ssize_t nread;
    TSK_INIT_PARAM_S param = {0};

    ret = (UINT32)pipe(g_pipe016Fds);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    for (i = 0; i < PIPE016_WR_LEN; i++) {
        g_pipe016Wbuf[i] = (CHAR)(i % 254 + 1); /* 254: avoid '\0' */
    }

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)Pipe016WriterTask;
    param.usTaskPrio = PIPE016_WR_PRIO;
    param.pcName = "p016wr";
    param.uwStackSize = 0x800; /* 2KB: write path only, data buffers are static */
    param.uwResved = LOS_TASK_STATUS_DETACHED;
#ifdef LOSCFG_KERNEL_SMP
    {
        cpu_set_t inheritCpuset;
        (void)sched_getaffinity(0, sizeof(cpu_set_t), &inheritCpuset);
        param.usCpuAffiMask = (UINT16)inheritCpuset.__bits[0];
    }
#endif
    ret = LOS_TaskCreate(&tid, &param);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    LOS_TaskDelay(PIPE016_POLL_LIMIT / 2); /* 50: ticks */

    nread = read(g_pipe016Fds[0], g_pipe016Rbuf, PIPE016_WR_LEN);
    ICUNIT_GOTO_EQUAL(nread, (ssize_t)PIPE016_WR_LEN, nread, EXIT);

    ret = memcmp(g_pipe016Rbuf, g_pipe016Wbuf, PIPE016_WR_LEN);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    for (i = 0; i < PIPE016_POLL_LIMIT; i++) {
        if (g_pipe016WriterDone == 1) {
            break;
        }
        LOS_TaskDelay(1);
    }
    ICUNIT_ASSERT_EQUAL(g_pipe016WriterDone, 1, g_pipe016WriterDone);
    (VOID)close(g_pipe016Fds[0]);
    (VOID)close(g_pipe016Fds[1]);
    return LOS_OK;
}

VOID ItPosixPipe016(VOID)
{
    TEST_ADD_CASE("ItPosixPipe016", Testcase, TEST_LIB, TEST_FN_FS_VFS, TEST_LEVEL1, TEST_FUNCTION);
}
