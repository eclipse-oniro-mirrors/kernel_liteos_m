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

#define TC008_FILE  FAT_TEST_MOUNT_POINT "/tc008_big.bin"
#define TC008_FILE2 FAT_TEST_MOUNT_POINT "/tc008_edge.bin"
#define TC008_SIZE  8192

static CHAR g_tc008Buf[TC008_SIZE];
static CHAR g_tc008Read[TC008_SIZE];

/* Summary: close(fd); expects OK/TC008_SIZE/12/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    INT32 i;
    CHAR buf[16];

    for (i = 0; i < TC008_SIZE; i++) {
        g_tc008Buf[i] = (CHAR)((i * 7 + 3) & 0xFF);
    }

    fd = open(TC008_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, g_tc008Buf, TC008_SIZE);
    ICUNIT_GOTO_EQUAL(ret, TC008_SIZE, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open(TC008_FILE, O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (VOID)memset_s(g_tc008Read, sizeof(g_tc008Read), 0, sizeof(g_tc008Read));
    ret = read(fd, g_tc008Read, TC008_SIZE);
    ICUNIT_GOTO_EQUAL(ret, TC008_SIZE, ret, EXIT);
    ret = memcmp(g_tc008Read, g_tc008Buf, TC008_SIZE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open(TC008_FILE2, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "AAAABBBBCCCC", 12);
    ICUNIT_GOTO_EQUAL(ret, 12, ret, EXIT);
    ret = lseek(fd, 508, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 508, ret, EXIT);
    ret = write(fd, "EFGH", 4); // 4, write across the 512-byte sector boundary.
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    ret = lseek(fd, 512, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 512, ret, EXIT);
    ret = write(fd, "IJKL", 4); // 4, write past the sector boundary.
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open(TC008_FILE2, O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = read(fd, buf, 12);
    ICUNIT_GOTO_EQUAL(ret, 12, ret, EXIT);
    ret = strncmp(buf, "AAAABBBBCCCC", 12);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = lseek(fd, 508, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 508, ret, EXIT);
    ret = read(fd, buf, 4);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    ret = strncmp(buf, "EFGH", 4);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = lseek(fd, 512, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 512, ret, EXIT);
    ret = read(fd, buf, 4);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    ret = strncmp(buf, "IJKL", 4);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    if (fd >= 0) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC008_FILE);
    (VOID)unlink(TC008_FILE2);
    return LOS_OK;
}

VOID ItLosFatfs008(VOID)
{
    TEST_ADD_CASE("ItLosFatfs008", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
