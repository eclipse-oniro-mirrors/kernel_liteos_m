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
#include <fcntl.h>

#define PIPE015_OPEN_NUM 62

/* Summary: close(openFds[i]); expects OK/sizeof(buf)/sizeof(rbuf)/..., openFds[i]!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 pipeFds[2] = {-1, -1}; /* 2: pipe fd pair */
    INT32 openFds[PIPE015_OPEN_NUM];
    INT32 ret;
    INT32 i;
    INT32 j;
    CHAR buf[8] = "edge15"; /* 8: buffer size */
    CHAR rbuf[8];

    for (i = 0; i < PIPE015_OPEN_NUM; i++) {
        openFds[i] = -1;
    }

    ret = pipe(pipeFds);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = write(pipeFds[1], buf, sizeof(buf));
    ICUNIT_GOTO_EQUAL(ret, sizeof(buf), ret, EXIT);
    ret = read(pipeFds[0], rbuf, sizeof(rbuf));
    ICUNIT_GOTO_EQUAL(ret, sizeof(rbuf), ret, EXIT);
    ret = memcmp(rbuf, buf, sizeof(buf));
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    for (i = 0; i < PIPE015_OPEN_NUM; i++) {
        openFds[i] = open("/dev/pipe0", O_RDONLY);
        ICUNIT_GOTO_NOT_EQUAL(openFds[i], -1, openFds[i], EXIT);
    }
    for (i = 0; i < PIPE015_OPEN_NUM; i++) {
        for (j = i + 1; j < PIPE015_OPEN_NUM; j++) {
            ICUNIT_GOTO_NOT_EQUAL(openFds[i], openFds[j], openFds[i], EXIT);
        }
    }

    errno = 0;
    ret = open("/dev/pipe0", O_RDONLY);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EBUSY, errno, EXIT);

    errno = 0;
    INT32 fullFds[2] = {-1, -1}; /* 2: pipe fd pair */
    ret = pipe(fullFds);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EBUSY, errno, EXIT);

    for (i = 0; i < PIPE015_OPEN_NUM; i++) {
        (VOID)close(openFds[i]);
        openFds[i] = -1;
    }
    (VOID)close(pipeFds[0]);
    pipeFds[0] = -1;
    (VOID)close(pipeFds[1]);
    pipeFds[1] = -1;

    INT32 reFds[2] = {-1, -1}; /* 2: pipe fd pair */
    ret = pipe(reFds);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = write(reFds[1], buf, sizeof(buf));
    ICUNIT_GOTO_EQUAL(ret, sizeof(buf), ret, EXIT_RE);
    ret = read(reFds[0], rbuf, sizeof(rbuf));
    ICUNIT_GOTO_EQUAL(ret, sizeof(rbuf), ret, EXIT_RE);
    ret = memcmp(rbuf, buf, sizeof(buf));
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_RE);
    (VOID)close(reFds[0]);
    (VOID)close(reFds[1]);
    return LOS_OK;
EXIT_RE:
    (VOID)close(reFds[0]);
    (VOID)close(reFds[1]);
EXIT:
    for (i = 0; i < PIPE015_OPEN_NUM; i++) {
        if (openFds[i] != -1) {
            (VOID)close(openFds[i]);
        }
    }
    if (pipeFds[0] != -1) {
        (VOID)close(pipeFds[0]);
    }
    if (pipeFds[1] != -1) {
        (VOID)close(pipeFds[1]);
    }
    return LOS_OK;
}

VOID ItPosixPipe015(VOID)
{
    TEST_ADD_CASE("ItPosixPipe015", Testcase, TEST_LIB, TEST_FN_FS_VFS, TEST_LEVEL2, TEST_FUNCTION);
}
