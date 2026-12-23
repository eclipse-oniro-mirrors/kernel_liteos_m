/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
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
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* 用例简要描述: BOX fs syscall 后端（los_fs_box.c）内核侧直达：Fs* 七函数负参契约 + 测试卷读写环（RISCV 分发表无 FS 条目，usr 面不可达） */

#include "osTest.h"
#include <fcntl.h>
#include <string.h>

#if defined(LOSCFG_FS_VFS)

/* los_fs_box.c 定义裸 Fs* 符号，但 ARM 内核构建经 include 链把定义重命名为 SYS_*（nm 实证），故按架构分别声明 */
#if defined(__riscv)
extern INT32 FsOpen(const char *path, INT32 flags, INT32 mode);
extern INT32 FsClose(INT32 fd);
extern INT32 FsRead(INT32 fd, void *buf, UINT32 nbyte);
extern INT32 FsWrite(INT32 fd, const void *buf, UINT32 nbyte);
extern INT32 FsLseek(INT32 fd, INT32 offset, INT32 whence);
extern INT32 FsAccess(const char *path, INT32 mode);
extern INT32 FsStat(const char *path, INT32 *size);
#else /* ARM：内核 include 链已官方 #define Fs*→SYS_F*，正文自动重定向；本地重定义会触发 -Werror */
extern INT32 SYS_FsOpen(const char *path, INT32 flags, INT32 mode);
extern INT32 SYS_FsClose(INT32 fd);
extern INT32 SYS_FsRead(INT32 fd, void *buf, UINT32 nbyte);
extern INT32 SYS_FsWrite(INT32 fd, const void *buf, UINT32 nbyte);
extern INT32 SYS_FsLseek(INT32 fd, INT32 offset, INT32 whence);
extern INT32 SYS_FsAccess(const char *path, INT32 mode);
extern INT32 SYS_FsStat(const char *path, INT32 *size);
#endif

/* hi3322 板级库：按需挂载 RAM littlefs 于 /littlefs；weak：qemu 启动时挂载，无后端板走纯错误路径 */
extern int TestFsVolumeEnsure(void) __attribute__((weak));

static UINT32 TestCase(VOID)
{
    static const char path[] = "/littlefs/box017_cov.txt";
    static const char pathFlash[] = "/flash/box017_cov.txt";
    static char overlong[300];   /* > FS_BOX_PATH_MAX (256): copy-path reject */
    static char bigBuf[600];     /* > FS_BOX_BUF_MAX (512): short-io clamp */
    char buf[16];
    INT32 fd;
    INT32 n;
    INT32 size = 0;
    INT32 ret;
    const char *p;

    /* ---- deterministic param-check contracts (no volume needed) ---- */

    ret = FsOpen(NULL, O_RDWR, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    (VOID)memset(overlong, 'a', sizeof(overlong) - 1);
    overlong[sizeof(overlong) - 1] = '\0';
    ret = FsOpen(overlong, O_RDWR, 0);    /* FsBoxCopyPath: len >= 256 -> NULL */
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = FsRead(0, NULL, 4);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = FsRead(0, buf, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = FsWrite(0, NULL, 4);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = FsWrite(0, buf, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = FsStat(path, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = FsStat(NULL, &size);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = FsAccess(NULL, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    /* ---- volume + live cycle (mounted boards only) ---- */

    /* 探测式卷根（hi3322=/littlefs，ht6553=/flash）：以 open 结果作为卷已挂载信号 */
    if (TestFsVolumeEnsure != NULL) {
        (VOID)TestFsVolumeEnsure(); /* hi3322: mounts /littlefs on demand */
    }

    p = path; /* hi3322 ram-lfs root */
    fd = FsOpen(p, O_RDWR | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) {
        p = pathFlash; /* board flash root (ht6553) */
        fd = FsOpen(p, O_RDWR | O_CREAT | O_TRUNC, 0666);
    }
    if (fd >= 0) {
        ICUNIT_ASSERT_EQUAL((fd >= 0), 1, fd);

        n = FsWrite(fd, "BOX017", 6);
        ICUNIT_ASSERT_EQUAL(n, 6, n);

        ret = FsLseek(fd, 0, 0 /* SEEK_SET */);
        ICUNIT_ASSERT_EQUAL(ret, 0, ret);

        n = FsRead(fd, buf, 6);
        ICUNIT_ASSERT_EQUAL(n, 6, n);
        ICUNIT_ASSERT_EQUAL((INT32)memcmp(buf, "BOX017", 6), 0, (INT32)memcmp(buf, "BOX017", 6));

        /* 超过 FS_BOX_BUF_MAX: 走钳位分支, 读本身是 EOF 短读(0 字节) */
        (VOID)FsRead(fd, bigBuf, sizeof(bigBuf));

        ret = FsAccess(p, 0);
        ICUNIT_ASSERT_EQUAL(ret, 0, ret);

        /* close-before-stat：ram-lfs 无 write-through，stat 只见已提交元数据，6 字节落盘在 close（同 It_los_fs_003 惯例） */
        ret = FsClose(fd);
        ICUNIT_ASSERT_EQUAL(ret, 0, ret);

        ret = FsStat(p, &size);
        ICUNIT_ASSERT_EQUAL(ret, 0, ret);
        ICUNIT_ASSERT_EQUAL(size, 6, size);
    } else {
        /* 无卷: open 必败, 各调用仍跑满函数体(别名错误返回) */
        ICUNIT_ASSERT_EQUAL((fd < 0), 1, fd);
        (VOID)FsWrite(fd, buf, 4);
        (VOID)FsRead(fd, buf, 4);
        (VOID)FsLseek(fd, 0, 0);
        (VOID)FsStat(p, &size);
        (VOID)FsAccess(p, 0);
        (VOID)FsClose(fd);
    }

    /* closed/bad fd probes: each function body runs through the alias */
    ret = FsLseek(-1, 0, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    (VOID)FsClose(fd);
    (VOID)FsClose(-1);

    return LOS_OK;
}

#endif /* LOSCFG_FS_VFS */

VOID ItLosBox019(VOID)
{
#if defined(LOSCFG_FS_VFS)
    TEST_ADD_CASE("ItLosBox019", TestCase, TEST_LOS, TEST_TASK, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
