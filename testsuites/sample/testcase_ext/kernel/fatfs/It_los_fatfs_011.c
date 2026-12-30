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

#define TC011_DIR  FAT_TEST_MOUNT_POINT "/tc011_d"
#define TC011_FILE TC011_DIR "/f.txt"

/* Summary: mkdir(FAT_TEST_MOUNT_POI); expects OK/-1, errno=ENOENT. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    struct stat st = {0};

    errno = 0;
    ret = open(FAT_TEST_MOUNT_POINT "/tc011_no_exist", O_RDONLY);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

    errno = 0;
    ret = stat(FAT_TEST_MOUNT_POINT "/tc011_no_exist", &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

    errno = 0;
    ret = mkdir(FAT_TEST_MOUNT_POINT, 0777);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EEXIST, errno, EXIT);

    ret = unlink(FAT_TEST_MOUNT_POINT);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = mkdir(TC011_DIR, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = open(TC011_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);
    ret = close(ret);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = rmdir(TC011_DIR);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = rename(FAT_TEST_MOUNT_POINT "/tc011_no_exist", FAT_TEST_MOUNT_POINT "/tc011_dst");
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

EXIT:
    (VOID)unlink(TC011_FILE);
    (VOID)rmdir(TC011_DIR);
    return LOS_OK;
}

VOID ItLosFatfs011(VOID)
{
    TEST_ADD_CASE("ItLosFatfs011", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
