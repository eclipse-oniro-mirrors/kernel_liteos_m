/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted under the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 * conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO
 * EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* ItLosFs004 - directory family: mkdir a nested sandbox, create a file
 * inside, list it with opendir/readdir/closedir, then clean up with
 * unlink/rmdir. */

#include "It_los_fs.h"

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)

static UINT32 TestCase(VOID)
{
    static UINT8 wbuf[64];
    const char *dir = IT_FS_DIR "/004";
    const char *file = IT_FS_DIR "/004/entry.bin";
    struct dirent *de;
    DIR *dp;
    UINT32 i;
    INT32 fd;
    INT32 n;
    INT32 found = 0;

    for (i = 0; i < sizeof(wbuf); i++) {
        wbuf[i] = (UINT8)(i * 3U + 0x1FU);
    }

    n = mkdir(dir, 0777);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    fd = open(file, O_CREAT | O_RDWR | O_TRUNC, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    n = write(fd, wbuf, sizeof(wbuf));
    ICUNIT_ASSERT_EQUAL(n, (INT32)sizeof(wbuf), n);
    n = close(fd);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    dp = opendir(dir);
    ICUNIT_ASSERT_NOT_EQUAL(dp, NULL, 0);
    while ((de = readdir(dp)) != NULL) {
        if (strcmp(de->d_name, "entry.bin") == 0) {
            found = 1;
        }
    }
    n = closedir(dp);
    ICUNIT_ASSERT_EQUAL(n, 0, n);
    ICUNIT_ASSERT_EQUAL(found, 1, found);

    n = unlink(file);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    n = rmdir(dir);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    return LOS_OK;
}

VOID ItLosFs004(VOID)
{
    TEST_ADD_CASE("ItLosFs004", TestCase, TEST_LOS, TEST_FS, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_FS_VFS && LOSCFG_FS_LITTLEFS */
