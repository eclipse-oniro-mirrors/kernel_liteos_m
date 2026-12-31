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

/* Summary: close(fds[0]); expects OK/(ssize_t)strlen(writeBuf)/writeBuf. */
static UINT32 Testcase(VOID)
{
    int fds[2];
    char writeBuf[16] = "double write";
    char readBuf[16] = {0};
    ssize_t ret;

    ret = pipe(fds);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = write(fds[1], writeBuf, strlen(writeBuf));
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)strlen(writeBuf), ret, EXIT);

    ret = write(fds[1], writeBuf, strlen(writeBuf));
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)strlen(writeBuf), ret, EXIT);

    ret = read(fds[0], readBuf, strlen(writeBuf));
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)strlen(writeBuf), ret, EXIT);
    ICUNIT_GOTO_EQUAL(memcmp(readBuf, writeBuf, strlen(writeBuf)), 0, readBuf[0], EXIT);

    (void)memset_s(readBuf, sizeof(readBuf), 0, sizeof(readBuf));
    ret = read(fds[0], readBuf, strlen(writeBuf));
    ICUNIT_GOTO_EQUAL(ret, (ssize_t)strlen(writeBuf), ret, EXIT);
    ICUNIT_GOTO_EQUAL(memcmp(readBuf, writeBuf, strlen(writeBuf)), 0, readBuf[0], EXIT);

    (void)close(fds[0]);
    (void)close(fds[1]);
    return LOS_OK;

EXIT:
    (void)close(fds[0]);
    (void)close(fds[1]);
    return LOS_NOK;
}

VOID ItPosixPipe002(void)
{
    TEST_ADD_CASE("ItPosixPipe002", Testcase, TEST_LIB, TEST_FN_FS_VFS, TEST_LEVEL0, TEST_FUNCTION);
}