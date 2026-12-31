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

/* Summary: close(fds[i][0]); expects OK/-1, created!=0. */
static UINT32 Testcase(VOID)
{
    INT32 fds[LOSCFG_BASE_IPC_MUX_LIMIT][2] = {0};
    INT32 ret;
    INT32 created = 0;
    INT32 i;

    for (i = 0; i < LOSCFG_BASE_IPC_MUX_LIMIT; i++) {
        ret = pipe(fds[i]);
        if (ret != 0) {
            break;
        }
        created++;
    }
    ICUNIT_GOTO_NOT_EQUAL(created, 0, created, EXIT);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOSPC, errno, EXIT);

    for (i = 0; i < created; i++) {
        (VOID)close(fds[i][0]);
        (VOID)close(fds[i][1]);
    }
    created = 0;

    INT32 newFds[2] = {-1, -1}; /* 2: pipe fd pair */
    ret = pipe(newFds);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (VOID)close(newFds[0]);
    (VOID)close(newFds[1]);

EXIT:
    for (i = 0; i < created; i++) {
        (VOID)close(fds[i][0]);
        (VOID)close(fds[i][1]);
    }
    return LOS_OK;
}

VOID ItPosixPipe014(VOID)
{
    TEST_ADD_CASE("ItPosixPipe014", Testcase, TEST_LIB, TEST_FN_FS_VFS, TEST_LEVEL2, TEST_FUNCTION);
}
