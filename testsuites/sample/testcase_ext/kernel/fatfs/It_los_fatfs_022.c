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
#include <poll.h>
#include <sys/ioctl.h>

#if defined(LOSCFG_SUPPORT_FATFS) && defined(LOSCFG_FS_VFS)

#define TC022_FILE FAT_TEST_MOUNT_POINT "/tc022_ctl.bin"

/* Summary: fcntl(fd); expects OK/(INT32)O_RDWR/(INT32)O_APPEND/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    INT32 ioctlArg = 0;
    struct pollfd pfd;

    fd = open(TC022_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);

    ret = fcntl(fd, F_GETFL);
    ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL((INT32)(ret & O_ACCMODE), (INT32)O_RDWR, ret, EXIT);

    ret = fcntl(fd, F_SETFL, O_APPEND);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = fcntl(fd, F_GETFL);
    ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL((INT32)(ret & O_APPEND), (INT32)O_APPEND, ret, EXIT);

    errno = 0;
    ret = fcntl(fd, 0xFF); // 0xFF, an unknown fcntl cmd.
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOSYS, errno, EXIT);

    errno = 0;
    ret = fcntl(-1, F_GETFL);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EBADF, errno, EXIT);

    errno = 0;
    ret = ioctl(fd, FIONREAD, &ioctlArg);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOTSUP, errno, EXIT);

    errno = 0;
    ret = ioctl(-1, FIONREAD);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    pfd.fd = fd;
    pfd.events = POLLIN;
    pfd.revents = 0;
    errno = 0;
    ret = poll(&pfd, 1, 0);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENODEV, errno, EXIT);

    errno = 0;
    ret = chmod(TC022_FILE, 0644);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOTSUP, errno, EXIT);

    errno = 0;
    ret = chmod("/tc022_no_mount/f", 0644);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

EXIT:
    if (fd != -1) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC022_FILE);
    return LOS_OK;
}

VOID ItLosFatfs022(VOID)
{
    TEST_ADD_CASE("ItLosFatfs022", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
