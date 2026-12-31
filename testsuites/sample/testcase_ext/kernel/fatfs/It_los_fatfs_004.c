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

#define TC004_F1    FAT_TEST_MOUNT_POINT "/tc004_f1.txt"
#define TC004_F2    FAT_TEST_MOUNT_POINT "/tc004_f2.txt"
#define TC004_D1    FAT_TEST_MOUNT_POINT "/tc004_d1"
#define TC004_D2    FAT_TEST_MOUNT_POINT "/tc004_d2"
#define TC004_INNER TC004_D2 "/in.txt"

/* Summary: close(fd); expects OK/6/-1, fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    CHAR buf[16];

    fd = open(TC004_F1, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "RENAME", 6);
    ICUNIT_GOTO_EQUAL(ret, 6, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = rename(TC004_F1, TC004_F2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    errno = 0;
    fd = open(TC004_F1, O_RDONLY);
    ICUNIT_GOTO_EQUAL(fd, -1, fd, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

    fd = open(TC004_F2, O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (VOID)memset_s(buf, sizeof(buf), 0, sizeof(buf));
    ret = read(fd, buf, 6);
    ICUNIT_GOTO_EQUAL(ret, 6, ret, EXIT);
    ret = strcmp(buf, "RENAME");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = mkdir(TC004_D1, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open(TC004_D1 "/in.txt", O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = rename(TC004_D1, TC004_D2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open(TC004_INNER, O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    errno = 0;
    ret = rename(FAT_TEST_MOUNT_POINT "/tc004_no_such", TC004_F2);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

EXIT:
    if (fd >= 0) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC004_F1);
    (VOID)unlink(TC004_F2);
    (VOID)unlink(TC004_INNER);
    (VOID)rmdir(TC004_D1);
    (VOID)rmdir(TC004_D2);
    return LOS_OK;
}

VOID ItLosFatfs004(VOID)
{
    TEST_ADD_CASE("ItLosFatfs004", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
