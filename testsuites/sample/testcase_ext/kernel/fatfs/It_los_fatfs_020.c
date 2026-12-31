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

#define TC020_DIR  FAT_TEST_MOUNT_POINT "/tc020_d"
#define TC020_FILE TC020_DIR "/tc020_f.bin"

/* Summary: remove(TC020_FILE); expects OK/6/(INT32)S_IFREG/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    struct stat st = {0};

    ret = mkdir(TC020_DIR, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open(TC020_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "020020", 6);
    ICUNIT_GOTO_EQUAL(ret, 6, ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = -1;

    ret = lstat(TC020_FILE, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((INT32)st.st_size, 6, st.st_size, EXIT);
    ICUNIT_GOTO_EQUAL((INT32)(st.st_mode & S_IFMT), (INT32)S_IFREG, st.st_mode, EXIT);

    ret = lstat(TC020_DIR, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((INT32)(st.st_mode & S_IFMT), (INT32)S_IFDIR, st.st_mode, EXIT);

    ret = access(TC020_FILE, F_OK | R_OK | W_OK | X_OK);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    errno = 0;
    ret = access(FAT_TEST_MOUNT_POINT "/tc020_no_exist", F_OK);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

    ret = remove(TC020_FILE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    errno = 0;
    ret = stat(TC020_FILE, &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

    ret = remove(TC020_DIR);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    errno = 0;
    ret = remove(TC020_DIR);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

EXIT:
    if (fd != -1) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC020_FILE);
    (VOID)rmdir(TC020_DIR);
    return LOS_OK;
}

VOID ItLosFatfs020(VOID)
{
    TEST_ADD_CASE("ItLosFatfs020", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
