/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted under the following conditions:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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
 * CONTRIBUTORS BE LIABLE FOR ANY INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
 * GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT
 * OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* ItLosBoxUsrFs001 - user-world file syscalls: FsOpen/FsWrite/FsRead/
 * FsLseek/FsAccess/stat/FsClose round trip over /flash, running in boxA's
 * user world. Lives in the fs family directory (user directive: fs cases
 * get their own dir, not the misc bucket). The per-box fd tables (M6Z-AU) mean the fd this case gets
 * resolves inside boxA's own table - the kernel test run never shares it.
 *
 * Compiled only when the build carries VFS+littlefs: the 512KB on-chip
 * flash cannot hold the UTS kernel-test suite plus the VFS tree together,
 * so on plain test.config builds this TU is an empty shell. The demo build
 * (debug.config) exercises the same syscall set from boxAEntry instead. */

/* 用例简要描述: boxA 用户态 fs syscall 全链路(open/write/lseek/read/close/access/stat 回环于 /flash/fs001.bin)，RISCV 线经 bug_isolate.h KERNEL_BUG_25_BOX_RISCV_FS_VENEER 宏控制注册 */

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)

/* O_RDWR=02 O_CREAT=0100 O_TRUNC=01000 (bits/fcntl.h); SEEK_SET=0 SEEK_CUR=1.
 * Literal octals because the usr TU has no fcntl.h on its include path. */
#define FS_TEST_OFLAGS  (02 | 0100 | 01000)

static UINT32 TestCase(VOID)
{
    static const char path[] = "/flash/fs001.bin";
    UINT8 wbuf[64];
    UINT8 rbuf[64];
    UINT32 i;
    INT32 fd;
    INT32 n;
    INT32 sz;
    INT32 bad = 0;

    for (i = 0; i < sizeof(wbuf); i++) {
        wbuf[i] = (UINT8)(i * 5U + 0x11U);
    }

    fd = open(path, FS_TEST_OFLAGS, 0644);
    ICUNIT_ASSERT_EQUAL(fd >= 3, 1, fd);

    n = write(fd, wbuf, sizeof(wbuf));
    ICUNIT_ASSERT_EQUAL(n, (INT32)sizeof(wbuf), n);

    n = lseek(fd, 0, 0 /* SEEK_SET */);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    n = read(fd, rbuf, sizeof(rbuf));
    ICUNIT_ASSERT_EQUAL(n, (INT32)sizeof(rbuf), n);
    for (i = 0; i < sizeof(rbuf); i++) {
        if (rbuf[i] != wbuf[i]) {
            bad++;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(bad, 0, bad);

    /* seek into the middle and verify the window */
    n = lseek(fd, 16, 0 /* SEEK_SET */);
    ICUNIT_ASSERT_EQUAL(n, 16, n);
    n = read(fd, rbuf, 32);
    ICUNIT_ASSERT_EQUAL(n, 32, n);
    for (i = 0; i < 32; i++) {
        if (rbuf[i] != wbuf[16 + i]) {
            bad++;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(bad, 0, bad);

    n = close(fd);
    ICUNIT_ASSERT_EQUAL(n, 0, n);

    n = access(path, 0 /* F_OK */);
    ICUNIT_ASSERT_EQUAL(n, 0, n);
    n = access("/flash/fs001_nope", 0);
    ICUNIT_ASSERT_EQUAL(n, -1, n);

    sz = -1;
    n = stat(path, &sz);
    ICUNIT_ASSERT_EQUAL(n, 0, n);
    ICUNIT_ASSERT_EQUAL(sz, (INT32)sizeof(wbuf), sz);

    return LOS_OK;
}

#endif /* LOSCFG_FS_VFS && LOSCFG_FS_LITTLEFS */

VOID ItLosBoxUsrFs001(VOID)
{
#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
    TEST_ADD_CASE("ItLosBoxUsrFs001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
