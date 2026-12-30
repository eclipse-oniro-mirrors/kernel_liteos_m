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

#define PIPE006_BUF_LEN  64
#define PIPE006_FILL_A   0x11
#define PIPE006_FILL_B   0x22
#define PIPE006_FILL_C   0x33

/* Summary: close(a[0]); expects OK/(ssize_t)PIPE006_BUF_LEN/(ssize_t)0, ret32=0. */
static UINT32 Testcase(VOID)
{
    INT32 a[2] = {-1, -1};
    INT32 b[2] = {-1, -1};
    INT32 c[2] = {-1, -1};
    CHAR wbuf[PIPE006_BUF_LEN];
    CHAR rbuf[PIPE006_BUF_LEN];
    ssize_t ret;
    INT32 ret32;

    ret32 = pipe(a);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE_ALL);
    ret32 = pipe(b);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE_ALL);

    (VOID)memset_s(wbuf, PIPE006_BUF_LEN, PIPE006_FILL_A, PIPE006_BUF_LEN);
    ret = write(a[1], wbuf, PIPE006_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE006_BUF_LEN, ret, EXIT_CLOSE_ALL);

    (VOID)memset_s(wbuf, PIPE006_BUF_LEN, PIPE006_FILL_B, PIPE006_BUF_LEN);
    ret = write(b[1], wbuf, PIPE006_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE006_BUF_LEN, ret, EXIT_CLOSE_ALL);

    (VOID)memset_s(rbuf, PIPE006_BUF_LEN, 0, PIPE006_BUF_LEN);
    ret = read(a[0], rbuf, PIPE006_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE006_BUF_LEN, ret, EXIT_CLOSE_ALL);
    (VOID)memset_s(wbuf, PIPE006_BUF_LEN, PIPE006_FILL_A, PIPE006_BUF_LEN);
    ICUNIT_GOTO_EQUAL((UINT32)memcmp(rbuf, wbuf, PIPE006_BUF_LEN), 0, rbuf[0], EXIT_CLOSE_ALL);

    (VOID)memset_s(wbuf, PIPE006_BUF_LEN, PIPE006_FILL_B, PIPE006_BUF_LEN);
    (VOID)memset_s(rbuf, PIPE006_BUF_LEN, 0, PIPE006_BUF_LEN);
    ret = read(b[0], rbuf, PIPE006_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE006_BUF_LEN, ret, EXIT_CLOSE_ALL);
    ICUNIT_GOTO_EQUAL((UINT32)memcmp(rbuf, wbuf, PIPE006_BUF_LEN), 0, rbuf[0], EXIT_CLOSE_ALL);

    ret32 = close(a[0]);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE_ALL);
    ret32 = close(a[1]);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE_ALL);

    ret32 = pipe(c);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE_ALL);
    ICUNIT_GOTO_EQUAL(c[0], a[0], c[0], EXIT_CLOSE_ALL);
    ICUNIT_GOTO_EQUAL(c[1], a[1], c[1], EXIT_CLOSE_ALL);

    (VOID)memset_s(wbuf, PIPE006_BUF_LEN, PIPE006_FILL_C, PIPE006_BUF_LEN);
    ret = write(c[1], wbuf, PIPE006_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE006_BUF_LEN, ret, EXIT_CLOSE_ALL);
    (VOID)memset_s(rbuf, PIPE006_BUF_LEN, 0, PIPE006_BUF_LEN);
    ret = read(c[0], rbuf, PIPE006_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)PIPE006_BUF_LEN, ret, EXIT_CLOSE_ALL);
    ICUNIT_GOTO_EQUAL((UINT32)memcmp(rbuf, wbuf, PIPE006_BUF_LEN), 0, rbuf[0], EXIT_CLOSE_ALL);

    ret32 = close(c[0]);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE_ALL);
    ret32 = close(c[1]);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE_ALL);

    ret32 = close(b[1]);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE_ALL);
    ret = read(b[0], rbuf, PIPE006_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)0, ret, EXIT_CLOSE_ALL);
    ret32 = close(b[0]);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT_CLOSE_ALL);

    return LOS_OK;

EXIT_CLOSE_ALL:
    (VOID)close(a[0]);
    (VOID)close(a[1]);
    (VOID)close(b[0]);
    (VOID)close(b[1]);
    (VOID)close(c[0]);
    (VOID)close(c[1]);
    return LOS_NOK;
}

VOID ItPosixPipe006(VOID)
{
    TEST_ADD_CASE("ItPosixPipe006", Testcase, TEST_LIB, TEST_FN_FS_VFS, TEST_LEVEL0, TEST_FUNCTION);
}
