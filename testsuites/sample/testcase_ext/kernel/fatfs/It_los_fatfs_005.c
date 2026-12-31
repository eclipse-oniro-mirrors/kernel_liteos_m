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

#define TC005_FILE  FAT_TEST_MOUNT_POINT "/tc005_a.txt"

/* Summary: lseek(fd); expects OK/10/2/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    CHAR buf[8];
    struct stat st = {0};

    fd = open(TC005_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "0123456789", 10);
    ICUNIT_GOTO_EQUAL(ret, 10, ret, EXIT);

    ret = lseek(fd, 2, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 2, ret, EXIT);
    ret = read(fd, buf, 2);
    ICUNIT_GOTO_EQUAL(ret, 2, ret, EXIT);
    ret = strncmp(buf, "23", 2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = lseek(fd, 2, SEEK_CUR);
    ICUNIT_GOTO_EQUAL(ret, 6, ret, EXIT);
    ret = read(fd, buf, 2);
    ICUNIT_GOTO_EQUAL(ret, 2, ret, EXIT);
    ret = strncmp(buf, "67", 2);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = lseek(fd, -3, SEEK_END);
    ICUNIT_GOTO_EQUAL(ret, 7, ret, EXIT);
    ret = read(fd, buf, 3);
    ICUNIT_GOTO_EQUAL(ret, 3, ret, EXIT);
    ret = strncmp(buf, "789", 3);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = lseek(fd, 20, SEEK_END);
    ICUNIT_GOTO_EQUAL(ret, 30, ret, EXIT);
    ret = write(fd, "Z", 1); // 1, write past EOF.
    ICUNIT_GOTO_EQUAL(ret, 1, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = stat(TC005_FILE, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(st.st_size, 31, st.st_size, EXIT);

    fd = open(TC005_FILE, O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = lseek(fd, 30, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 30, ret, EXIT);
    ret = read(fd, buf, 1);
    ICUNIT_GOTO_EQUAL(ret, 1, ret, EXIT);
    ret = strncmp(buf, "Z", 1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    if (fd >= 0) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC005_FILE);
    return LOS_OK;
}

VOID ItLosFatfs005(VOID)
{
    TEST_ADD_CASE("ItLosFatfs005", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
