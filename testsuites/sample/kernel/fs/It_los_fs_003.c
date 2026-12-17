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

/* ItLosFs003 - stat reports the file size; access accepts F_OK/R_OK/W_OK
 * on an existing file and reports a missing path. */

#include "It_los_fs.h"

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)

static UINT32 TestCase(VOID)
{
    static UINT8 wbuf[512];
    const char *path = IT_FS_DIR "/003.bin";
    struct stat st;
    UINT32 i;
    INT32 fd;
    INT32 n;

    for (i = 0; i < sizeof(wbuf); i++) {
        wbuf[i] = (UINT8)(i * 13U + 0x71U);
    }

    fd = open(path, O_CREAT | O_RDWR | O_TRUNC, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    n = write(fd, wbuf, sizeof(wbuf));
    ICUNIT_ASSERT_EQUAL(n, (INT32)sizeof(wbuf), n);
    n = close(fd);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    n = stat(path, &st);
    ICUNIT_ASSERT_EQUAL(n, 0, n);
    ICUNIT_ASSERT_EQUAL((INT32)st.st_size, (INT32)sizeof(wbuf), (INT32)st.st_size);

    n = access(path, F_OK);
    ICUNIT_ASSERT_EQUAL(n, 0, n);
    n = access(path, R_OK);
    ICUNIT_ASSERT_EQUAL(n, 0, n);
    n = access(path, W_OK);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    n = access(IT_FS_DIR "/nope.bin", F_OK);
    ICUNIT_ASSERT_EQUAL(n, -1, n);

    n = unlink(path);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    return LOS_OK;
}

VOID ItLosFs003(VOID)
{
    TEST_ADD_CASE("ItLosFs003", TestCase, TEST_LOS, TEST_FS, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_FS_VFS && LOSCFG_FS_LITTLEFS */
