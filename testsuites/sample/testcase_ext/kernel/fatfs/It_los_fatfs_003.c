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

#define TC003_DIR   FAT_TEST_MOUNT_POINT "/tc003_d"
#define TC003_DIR_A TC003_DIR "/a"
#define TC003_DIR_B TC003_DIR_A "/b"
#define TC003_FILE  TC003_DIR_B "/f.txt"

/* Summary: rmdir(TC003_DIR); expects OK/1/2/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    struct stat st = {0};
    struct dirent *entry = NULL;
    DIR *dir = NULL;
    INT32 foundA = 0;

    ret = mkdir(TC003_DIR, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir(TC003_DIR_A, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir(TC003_DIR_B, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = stat(TC003_DIR, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(S_ISDIR(st.st_mode), 1, 0, EXIT);

    fd = open(TC003_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "XY", 2);
    ICUNIT_GOTO_EQUAL(ret, 2, ret, EXIT);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = rmdir(TC003_DIR);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    dir = opendir(TC003_DIR);
    ICUNIT_GOTO_NOT_EQUAL(dir, NULL, 0, EXIT);
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, "a") == 0) {
            foundA = 1;
            break;
        }
    }
    (VOID)closedir(dir);
    dir = NULL;
    ICUNIT_GOTO_EQUAL(foundA, 1, foundA, EXIT);

    ret = unlink(TC003_FILE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = rmdir(TC003_DIR_B);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = rmdir(TC003_DIR_A);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = rmdir(TC003_DIR);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    dir = opendir(TC003_DIR);
    ICUNIT_GOTO_EQUAL(dir, NULL, 0, EXIT);

EXIT:
    if (fd >= 0) {
        (VOID)close(fd);
    }
    if (dir != NULL) {
        (VOID)closedir(dir);
    }
    (VOID)unlink(TC003_FILE);
    (VOID)rmdir(TC003_DIR_B);
    (VOID)rmdir(TC003_DIR_A);
    (VOID)rmdir(TC003_DIR);
    return LOS_OK;
}

VOID ItLosFatfs003(VOID)
{
    TEST_ADD_CASE("ItLosFatfs003", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
