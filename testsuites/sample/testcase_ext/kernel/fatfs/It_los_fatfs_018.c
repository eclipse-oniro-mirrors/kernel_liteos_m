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

#define TC018_FILE FAT_TEST_MOUNT_POINT "/tc018_fdops.bin"

static INT32 TcBufCmp(const CHAR *a, const CHAR *b, INT32 len)
{
    INT32 i;

    for (i = 0; i < len; i++) {
        if (a[i] != b[i]) {
            return (INT32)(a[i] - b[i]);
        }
    }
    return 0;
}

static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    INT32 rd = -1;
    CHAR buf[8] = {0};
    struct stat st = {0};

    fd = open(TC018_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "01801801", 8);
    ICUNIT_GOTO_EQUAL(ret, 8, ret, EXIT);

    /* FatFs 在 fsync/close 时才把最新尺寸写回目录项, 先落盘再断言 fstat 尺寸 */
    ret = fsync(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    errno = 0;
    ret = fstat(fd, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((INT32)st.st_size, 8, st.st_size, EXIT);
    ICUNIT_GOTO_EQUAL((INT32)(st.st_mode & S_IFMT), (INT32)S_IFREG, st.st_mode, EXIT);

    /* FatFs FS_LOCK 语义: 写模式句柄持有期间, 同文件重复打开(含只读)被拒绝 */
    errno = 0;
    rd = open(TC018_FILE, O_RDONLY);
    ICUNIT_GOTO_EQUAL(rd, -1, rd, EXIT);

    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = -1;

    rd = open(TC018_FILE, O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(rd, -1, rd, EXIT);
    ret = read(rd, buf, 8);
    ICUNIT_GOTO_EQUAL(ret, 8, ret, EXIT);
    ret = TcBufCmp(buf, "01801801", 8);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    errno = 0;
    ret = fstat(-1, &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

EXIT:
    (VOID)close(rd);
    (VOID)close(fd);
    (VOID)unlink(TC018_FILE);
    return LOS_OK;
}

VOID ItLosFatfs018(VOID)
{
    TEST_ADD_CASE("ItLosFatfs018", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
