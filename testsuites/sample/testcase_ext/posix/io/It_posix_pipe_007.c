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

#define PIPE007_W1_LEN    600
#define PIPE007_R1_LEN    400
#define PIPE007_W2_LEN    500
#define PIPE007_R2_LEN    700
#define PIPE007_TOTAL_LEN (PIPE007_W1_LEN + PIPE007_W2_LEN)

/* Summary: readIndex(0)<writeIndex(600); expects (ssize_t)PIPE007_W1_LEN/(ssize_t)PIPE007_R1_LEN/..., ret32=0. */
static UINT32 Testcase(VOID)
{
    INT32 fds[2] = {-1, -1};
    CHAR wstream[PIPE007_TOTAL_LEN];
    CHAR rstream[PIPE007_TOTAL_LEN];
    UINT32 i;
    ssize_t ret;
    INT32 ret32;

    for (i = 0; i < PIPE007_TOTAL_LEN; i++) {
        wstream[i] = (CHAR)((i * 7 + 3) & 0xFF);
    }
    (VOID)memset_s(rstream, PIPE007_TOTAL_LEN, 0, PIPE007_TOTAL_LEN);

    ret32 = pipe(fds);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT);

    ret = write(fds[1], wstream, PIPE007_W1_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE007_W1_LEN, ret, EXIT_CLOSE);

    ret = read(fds[0], rstream, PIPE007_R1_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE007_R1_LEN, ret, EXIT_CLOSE);

    ret = write(fds[1], &wstream[PIPE007_W1_LEN], PIPE007_W2_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE007_W2_LEN, ret, EXIT_CLOSE);

    ret = read(fds[0], &rstream[PIPE007_R1_LEN], PIPE007_R2_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE007_R2_LEN, ret, EXIT_CLOSE);

    ICUNIT_GOTO_EQUAL((UINT32)memcmp(rstream, wstream, PIPE007_TOTAL_LEN), 0,
                      rstream[0], EXIT_CLOSE);

    (VOID)close(fds[0]);
    (VOID)close(fds[1]);
    return LOS_OK;

EXIT_CLOSE:
    (VOID)close(fds[0]);
    (VOID)close(fds[1]);
EXIT:
    return LOS_NOK;
}

VOID ItPosixPipe007(VOID)
{
    TEST_ADD_CASE("ItPosixPipe007", Testcase, TEST_LIB, TEST_FN_FS_VFS, TEST_LEVEL0, TEST_FUNCTION);
}
