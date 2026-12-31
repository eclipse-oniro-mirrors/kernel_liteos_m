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
#include <poll.h>
#include "los_memory.h"

#define PIPE017_ROUNDS 2

/* Summary: close(warmup[0]); expects OK, memUsedAfter=memUsedBefore. */
static UINT32 Testcase(VOID)
{
    int fa[2]; /* 2, pipe fd pair */
    int fb[2]; /* 2, pipe fd pair */
    int ret;
    UINT32 round;
    UINT32 memUsedBefore;
    UINT32 memUsedAfter;
    struct pollfd pfds[2]; /* 2, two not-ready fds in one poll call */
    int warmup[2]; /* 2, warmup pipe fd pair */

    LOS_TaskDelay(20); /* 20: settle pending reclaims before sampling */

    ret = pipe(warmup);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    close(warmup[0]);
    close(warmup[1]);

    ret = pipe(fa);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pipe(fb);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    memUsedBefore = LOS_MemTotalUsedGet(m_aucSysMem0);

    for (round = 0; round < PIPE017_ROUNDS; round++) {
        (VOID)memset_s(pfds, sizeof(pfds), 0, sizeof(pfds));
        pfds[0].fd = fa[0];
        pfds[0].events = POLLIN;
        pfds[1].fd = fb[0];
        pfds[1].events = POLLIN;
        ret = poll(pfds, 2, 50); /* 2: nfds, 50: timeout ms */
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }

    memUsedAfter = LOS_MemTotalUsedGet(m_aucSysMem0);
    dprintf("[Pipe017] memUsed before=%u after=%u delta=%d (expect 0)\n",
            memUsedBefore, memUsedAfter, (INT32)(memUsedAfter - memUsedBefore));

    ICUNIT_GOTO_EQUAL(memUsedAfter, memUsedBefore, memUsedAfter, EXIT);

EXIT:
    close(fa[0]);
    close(fa[1]);
    close(fb[0]);
    close(fb[1]);
    return LOS_OK;
}

VOID ItPosixPipe017(VOID)
{
    TEST_ADD_CASE("ItPosixPipe017", Testcase, TEST_LIB, TEST_FN_FS_VFS, TEST_LEVEL0, TEST_FUNCTION);
}
