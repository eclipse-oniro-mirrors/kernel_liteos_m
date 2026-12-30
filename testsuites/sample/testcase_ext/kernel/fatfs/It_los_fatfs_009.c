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

#define TC009_LFN   FAT_TEST_MOUNT_POINT                        \
                    "/tc009_ThisIsAVeryLongFileNameOver8dot3Limit" \
                    "_abcdefghijklmnopqrstuvwxyz_0123456789.txt"
#define TC009_LFN_BASE "tc009_ThisIsAVeryLongFileNameOver8dot3Limit_abcdefghijklmnopqrstuvwxyz_0123456789.txt"
#define TC009_SHORT FAT_TEST_MOUNT_POINT "/tc009s.txt"

/* Summary: unlink(TC009_LFN); expects OK/3/-1/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    struct stat st = {0};
    struct dirent *entry = NULL;
    DIR *dir = NULL;
    INT32 foundLfn = 0;

    fd = open(TC009_LFN, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "LFN", 3);
    ICUNIT_GOTO_EQUAL(ret, 3, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = stat(TC009_LFN, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(st.st_size, 3, st.st_size, EXIT);

    dir = opendir(FAT_TEST_MOUNT_POINT);
    ICUNIT_GOTO_NOT_EQUAL(dir, NULL, 0, EXIT);
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, TC009_LFN_BASE) == 0) {
            foundLfn = 1;
            break;
        }
    }
    (VOID)closedir(dir);
    dir = NULL;
    ICUNIT_GOTO_EQUAL(foundLfn, 1, foundLfn, EXIT);

    ret = unlink(TC009_LFN);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    errno = 0;
    ret = stat(TC009_LFN, &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

    fd = open(TC009_SHORT, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "83", 2);
    ICUNIT_GOTO_EQUAL(ret, 2, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat(TC009_SHORT, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = unlink(TC009_SHORT);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    if (fd >= 0) {
        (VOID)close(fd);
    }
    if (dir != NULL) {
        (VOID)closedir(dir);
    }
    (VOID)unlink(TC009_LFN);
    (VOID)unlink(TC009_SHORT);
    return LOS_OK;
}

VOID ItLosFatfs009(VOID)
{
    TEST_ADD_CASE("ItLosFatfs009", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
