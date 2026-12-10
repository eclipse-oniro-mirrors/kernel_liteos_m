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

/* ItLosFs005 - persistence across an unmount/mount cycle: the file and
 * its contents must survive (littlefs journal replay). Uses the board
 * storage API, so it only exists on boards that provide spi_flash.h. */

#include "It_los_fs.h"

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
#if IT_FS_BOARD_STORAGE

static UINT32 TestCase(VOID)
{
    static UINT8 wbuf[512];
    static UINT8 rbuf[512];
    const char *path = IT_FS_DIR "/005.bin";
    UINT32 i;
    INT32 fd;
    INT32 n;

    for (i = 0; i < sizeof(wbuf); i++) {
        wbuf[i] = (UINT8)(i * 17U + 0xC3U);
    }

    fd = open(path, O_CREAT | O_RDWR | O_TRUNC, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    n = write(fd, wbuf, sizeof(wbuf));
    ICUNIT_ASSERT_EQUAL(n, (INT32)sizeof(wbuf), n);
    n = close(fd);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    n = SpiFlashLittlefsUmount();
    ICUNIT_ASSERT_EQUAL(n, 0, n);
    n = SpiFlashLittlefsMount();
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    fd = open(path, O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    n = read(fd, rbuf, sizeof(rbuf));
    ICUNIT_ASSERT_EQUAL(n, (INT32)sizeof(rbuf), n);
    for (i = 0; i < sizeof(rbuf); i++) {
        ICUNIT_ASSERT_EQUAL(rbuf[i], wbuf[i], (INT32)i);
    }
    n = close(fd);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    n = unlink(path);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    return LOS_OK;
}

VOID ItLosFs005(VOID)
{
    TEST_ADD_CASE("ItLosFs005", TestCase, TEST_LOS, TEST_FS, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* IT_FS_BOARD_STORAGE */
#endif /* LOSCFG_FS_VFS && LOSCFG_FS_LITTLEFS */
