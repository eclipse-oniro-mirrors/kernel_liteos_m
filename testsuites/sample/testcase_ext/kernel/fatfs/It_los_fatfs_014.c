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

#if defined(LOSCFG_SUPPORT_FATFS) && defined(LOSCFG_FS_VFS)

#define TC014_FILE  FAT_TEST_MOUNT_POINT "/tc014_a.bin"
#define TC014_FILE2 FAT_TEST_MOUNT_POINT "/tc014_b.txt"

static CHAR g_tc014Buf[1024];

/* Summary: close(fd); expects OK/sizeof(g_tc014Buf)/-1/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;

    fd = open(TC014_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, g_tc014Buf, sizeof(g_tc014Buf));
    ICUNIT_GOTO_EQUAL(ret, sizeof(g_tc014Buf), ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    FatTestDiskSetFailAt(0);
    fd = open(TC014_FILE, O_RDWR);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT_INJ);
    errno = 0;
    ret = write(fd, g_tc014Buf, 600); // 600, write across sectors to trigger the first disk_write.
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT_INJ);
    ICUNIT_GOTO_EQUAL(errno, EIO, errno, EXIT_INJ);
    ret = close(fd);
    fd = -1;
    FatTestDiskClearFail();
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = unlink(TC014_FILE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open(TC014_FILE2, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "RECOVER", 7);
    ICUNIT_GOTO_EQUAL(ret, 7, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = unlink(TC014_FILE2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;

EXIT_INJ:
    FatTestDiskClearFail();

EXIT:
    if (fd >= 0) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC014_FILE);
    (VOID)unlink(TC014_FILE2);
    return LOS_OK;
}

VOID ItLosFatfs014(VOID)
{
    TEST_ADD_CASE("ItLosFatfs014", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
