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

#include "osTest.h"
#include "It_los_fatfs.h"
#include <sys/uio.h>

#if defined(LOSCFG_SUPPORT_FATFS) && defined(LOSCFG_FS_VFS)

#define TC021_FILE FAT_TEST_MOUNT_POINT "/tc021_pos.bin"

static INT32 TcBufCmp(const CHAR *a, const CHAR *b, INT32 len)
{
    INT32 i;

    for (i = 0; i < len; i++) {
        if (a[i] != b[i]) {
            return (INT32)(a[i] - b[i]);
        }
    }
    return 0;
}

/* Summary: lseek(fd); expects OK/16/4/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    INT32 pos;
    CHAR buf[8] = {0};
    CHAR bufA[8] = {0};
    CHAR bufB[8] = {0};
    struct iovec iov[2];
    struct iovec wiov[2];

    fd = open(TC021_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "AAAABBBBCCCCDDDD", 16);
    ICUNIT_GOTO_EQUAL(ret, 16, ret, EXIT);

    pos = lseek(fd, 0, SEEK_CUR);
    ICUNIT_GOTO_EQUAL(pos, 16, pos, EXIT);

    ret = pread(fd, buf, 4, 0);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    ret = TcBufCmp(buf, "AAAA", 4);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    pos = lseek(fd, 0, SEEK_CUR);
    ICUNIT_GOTO_EQUAL(pos, 16, pos, EXIT);

    ret = pread(fd, buf, 4, 8);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    ret = TcBufCmp(buf, "CCCC", 4);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pwrite(fd, "X", 1, 4);
    ICUNIT_GOTO_EQUAL(ret, 1, ret, EXIT);

    pos = lseek(fd, 0, SEEK_CUR);
    ICUNIT_GOTO_EQUAL(pos, 16, pos, EXIT);

    ret = pread(fd, buf, 4, 4);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    ret = TcBufCmp(buf, "XBBB", 4);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = lseek(fd, 0, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    iov[0].iov_base = bufA;
    iov[0].iov_len = 8;
    iov[1].iov_base = bufB;
    iov[1].iov_len = 8;
    ret = readv(fd, iov, 2);
    ICUNIT_GOTO_EQUAL(ret, 16, ret, EXIT);
    ret = TcBufCmp(bufA, "AAAAXBBB", 8);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = TcBufCmp(bufB, "CCCCDDDD", 8);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = lseek(fd, 0, SEEK_END);
    ICUNIT_GOTO_EQUAL(ret, 16, ret, EXIT);
    wiov[0].iov_base = (CHAR *)"EE";
    wiov[0].iov_len = 2;
    wiov[1].iov_base = (CHAR *)"FF";
    wiov[1].iov_len = 2;
    ret = writev(fd, wiov, 2);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);

    pos = lseek(fd, 0, SEEK_END);
    ICUNIT_GOTO_EQUAL(pos, 20, pos, EXIT);

    ret = pread(fd, buf, 4, 16);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    ret = TcBufCmp(buf, "EEFF", 4);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = readv(fd, NULL, 2);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = readv(fd, iov, 0);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    errno = 0;
    ret = pread(fd, NULL, 4, 0);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EFAULT, errno, EXIT);

EXIT:
    if (fd != -1) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC021_FILE);
    return LOS_OK;
}

VOID ItLosFatfs021(VOID)
{
    TEST_ADD_CASE("ItLosFatfs021", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
