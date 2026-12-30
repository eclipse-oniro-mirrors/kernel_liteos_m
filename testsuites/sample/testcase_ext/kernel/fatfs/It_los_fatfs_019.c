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

#define TC019_FILE FAT_TEST_MOUNT_POINT "/tc019_lifecycle.bin"

static BOOL g_tc019Unmounted = FALSE;
static BOOL g_tc019RoRemount = FALSE;

/* Summary: close(fd); expects OK/-1, fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    INT32 statRet = 0;
    INT32 statErrno = 0;
    INT32 roFsyncRet = 0;
    INT32 roFsyncErrno = 0;
    INT32 roChmodRet = 0;
    INT32 roChmodErrno = 0;
    struct stat st = {0};

    fd = open(TC019_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);

    errno = 0;
    ret = umount2(FAT_TEST_MOUNT_POINT, 0);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EBUSY, errno, EXIT);

    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = -1;

    errno = 0;
    ret = umount2(FAT_TEST_MOUNT_POINT "/tc019_sub", 0);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    errno = 0;
    ret = umount2("/tc019_no_such_mp", 0);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

    ret = umount2(FAT_TEST_MOUNT_POINT, MNT_FORCE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    g_tc019Unmounted = TRUE;

    errno = 0;
    statRet = stat(TC019_FILE, &st);
    statErrno = errno;

    ret = mount(FAT_TEST_PART_NAME, FAT_TEST_MOUNT_POINT, "vfat", 0, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    g_tc019Unmounted = FALSE;

    ICUNIT_GOTO_EQUAL(statRet, -1, statRet, EXIT);
    ICUNIT_GOTO_EQUAL(statErrno, ENOENT, statErrno, EXIT);

    fd = open(TC019_FILE, O_RDWR);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);

    ret = mount(FAT_TEST_PART_NAME, FAT_TEST_MOUNT_POINT, "vfat",
                (unsigned long)(MS_REMOUNT | MS_RDONLY), NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    g_tc019RoRemount = TRUE;

    errno = 0;
    roFsyncRet = fsync(fd);
    roFsyncErrno = errno;
    errno = 0;
    roChmodRet = chmod(TC019_FILE, 0644);
    roChmodErrno = errno;

    ret = mount(FAT_TEST_PART_NAME, FAT_TEST_MOUNT_POINT, "vfat", MS_REMOUNT, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    g_tc019RoRemount = FALSE;

    ICUNIT_GOTO_EQUAL(roFsyncRet, -1, roFsyncRet, EXIT);
    ICUNIT_GOTO_EQUAL(roFsyncErrno, EACCES, roFsyncErrno, EXIT);
    ICUNIT_GOTO_EQUAL(roChmodRet, -1, roChmodRet, EXIT);
    ICUNIT_GOTO_EQUAL(roChmodErrno, EROFS, roChmodErrno, EXIT);

EXIT:
    if (g_tc019RoRemount) {
        (VOID)mount(FAT_TEST_PART_NAME, FAT_TEST_MOUNT_POINT, "vfat", MS_REMOUNT, NULL);
        g_tc019RoRemount = FALSE;
    }
    if (g_tc019Unmounted) {
        (VOID)mount(FAT_TEST_PART_NAME, FAT_TEST_MOUNT_POINT, "vfat", 0, NULL);
        g_tc019Unmounted = FALSE;
    }
    if (fd != -1) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC019_FILE);
    return LOS_OK;
}

VOID ItLosFatfs019(VOID)
{
    TEST_ADD_CASE("ItLosFatfs019", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
