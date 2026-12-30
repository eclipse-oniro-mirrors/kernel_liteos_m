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

#include "It_los_shell.h"
#include "shcmd.h"
#include <unistd.h>

#if defined(LOSCFG_SHELL) && defined(LOSCFG_SHELL_LK)

#define LK017_LEVEL_ERROR 2
#define LK017_LEVEL_WARN  3
#define LK017_LEVEL_DEBUG  5
#define LK017_PROBE_FILE  "/littlefs/lk017probe"

#if defined(LOSCFG_FS_LITTLEFS) && defined(LOSCFG_PLATFORM_QEMU_ARM_VIRT_CM4)
#define LK017_QEMU_ROOTFS 1
#include <fcntl.h>
#include <sys/stat.h>
#include "los_fs.h"
#include "flash/ram_virt_flash.h"
#else
#define LK017_QEMU_ROOTFS 0
#endif

#if (LK017_QEMU_ROOTFS == 1)

#define LK017_RAM_BLOCKS 64
#define LK017_RAM_BLOCK_SIZE 512
#define LK017_RAM_IO_SIZE 64
#define LK017_RAM_DEV_SIZE (LK017_RAM_BLOCKS * LK017_RAM_BLOCK_SIZE)
static UINT8 g_lk017RamDev[LK017_RAM_DEV_SIZE];
static volatile UINT32 g_lk017RamBase = 0;
static volatile UINT32 g_lk017RamBased = 0;

static int Lk017RamRead(int partition, UINT32 *offset, void *buf, UINT32 size)
{
    (VOID)partition;
    if (g_lk017RamBased == 0) {
        g_lk017RamBase = *offset;
        g_lk017RamBased = 1;
    }
    if ((*offset < g_lk017RamBase) || (*offset + size > g_lk017RamBase + sizeof(g_lk017RamDev))) {
        return -1;
    }
    (VOID)memcpy_s(buf, size, g_lk017RamDev + (*offset - g_lk017RamBase), size);
    return 0;
}

static int Lk017RamWrite(int partition, UINT32 *offset, const void *buf, UINT32 size)
{
    (VOID)partition;
    if (g_lk017RamBased == 0) {
        g_lk017RamBase = *offset;
        g_lk017RamBased = 1;
    }
    if ((*offset < g_lk017RamBase) || (*offset + size > g_lk017RamBase + sizeof(g_lk017RamDev))) {
        return -1;
    }
    (VOID)memcpy_s(g_lk017RamDev + (*offset - g_lk017RamBase), size, buf, size);
    return 0;
}

static int Lk017RamErase(int partition, UINT32 offset, UINT32 size)
{
    (VOID)partition;
    if (g_lk017RamBased == 0) {
        g_lk017RamBase = offset;
        g_lk017RamBased = 1;
    }
    if ((offset < g_lk017RamBase) || (offset + size > g_lk017RamBase + sizeof(g_lk017RamDev))) {
        return -1;
    }
    (VOID)memset_s(g_lk017RamDev + (offset - g_lk017RamBase), size, 0, size);
    return 0;
}

static VOID Lk017FillVirtCfg(struct PartitionCfg *cfg)
{
    (VOID)memset_s(cfg, sizeof(*cfg), 0, sizeof(*cfg));
    cfg->partNo = FLASH_PARTITION_DATA0;
    cfg->blockSize = 4096;
    cfg->blockCount = 2048;
    cfg->readSize = 256;
    cfg->writeSize = 256;
    cfg->cacheSize = 256;
    cfg->lookaheadSize = 16;
    cfg->blockCycles = 1000;
    cfg->readFunc = (int (*)(int, UINT32 *, void *, UINT32))virt_flash_read;
    cfg->writeFunc = (int (*)(int, UINT32 *, const void *, UINT32))virt_flash_write;
    cfg->eraseFunc = (int (*)(int, UINT32, UINT32))virt_flash_erase;
}
#endif /* LOSCFG_FS_LITTLEFS */

/* Summary: OsShellInit/OsShellCmdLs; expects OK/-1, fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    const CHAR *argvLvOnly[1] = {"level"};
    const CHAR *argvLvOver[2] = {"level", "9"};
    const CHAR *argvLvNan[2] = {"level", "abc"};
    const CHAR *argvLvWarn[2] = {"level", "3"};
    const CHAR *argvLvReset[2] = {"level", "2"};
    const CHAR *argvMdOver[2] = {"module", "9"};
    const CHAR *argvMdOk[2] = {"module", "2"};
    const CHAR *argvPathNull[2] = {"path", NULL};
    const CHAR *argvPathBad[2] = {"path", "/no_such_dir_017/f"};
    const CHAR *argvUnknown[2] = {"xyz", "1"};
#if (LK017_QEMU_ROOTFS == 1)
    struct PartitionCfg cfg;
    struct stat st = {0};
    INT32 fd = -1;
    INT32 rootMounted = 0;
    INT32 littlefsOff = 0;
    const CHAR *argvRoot[1] = {"/"};
#endif

    ret = (INT32)OsShellInit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = CmdLog(1, argvLvOnly);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = CmdLog(2, argvLvOver);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = CmdLog(2, argvLvNan);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = CmdLog(2, argvLvWarn);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = CmdLog(2, argvMdOver);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = CmdLog(2, argvMdOk);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = CmdLog(2, argvPathNull);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = CmdLog(2, argvPathBad);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = CmdLog(2, argvUnknown);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

#if (LK017_QEMU_ROOTFS == 1)
    g_lk017RamBase = 0;
    g_lk017RamBased = 0;

    fd = open(LK017_PROBE_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (VOID)close(fd);
    fd = -1;

    ret = umount("/littlefs");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    littlefsOff = 1;
    (VOID)memset_s(&cfg, sizeof(cfg), 0, sizeof(cfg));
    cfg.blockSize = LK017_RAM_BLOCK_SIZE;
    cfg.blockCount = LK017_RAM_BLOCKS;
    cfg.readSize = LK017_RAM_IO_SIZE;
    cfg.writeSize = LK017_RAM_IO_SIZE;
    cfg.cacheSize = LK017_RAM_IO_SIZE;
    cfg.lookaheadSize = 8;
    cfg.blockCycles = 2;
    cfg.readFunc = Lk017RamRead;
    cfg.writeFunc = Lk017RamWrite;
    cfg.eraseFunc = Lk017RamErase;
    cfg.partNo = FLASH_PARTITION_DATA0;
    ret = mount(NULL, "/", "littlefs", 0, &cfg);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    rootMounted = 1;
    ret = OsShellCmdLs(1, argvRoot);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = umount("/");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    rootMounted = 0;
    Lk017FillVirtCfg(&cfg);
    ret = mount(NULL, "/littlefs", "littlefs", 0, &cfg);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    littlefsOff = 0;
    ret = stat(LK017_PROBE_FILE, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
#endif

    ret = CmdLog(2, argvLvReset);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

#ifdef LOSCFG_SHELL_DMESG
    (VOID)LOS_DmesgLvSet(LK017_LEVEL_DEBUG);
    LOS_LkPrint(LK017_LEVEL_WARN, "ItLosShell017", 0, "lk to dmesg record test\r\n");
    (VOID)LOS_DmesgLvSet(LK017_LEVEL_ERROR);
#endif

EXIT:
#if (LK017_QEMU_ROOTFS == 1)
    if (rootMounted == 1) {
        (VOID)umount("/");
    }
    if (littlefsOff == 1) {
        Lk017FillVirtCfg(&cfg);
        (VOID)mount(NULL, "/littlefs", "littlefs", 0, &cfg);
    }
    if (fd >= 0) {
        (VOID)close(fd);
    }
    (VOID)unlink(LK017_PROBE_FILE);
#endif
    (VOID)CmdLog(2, argvLvReset);
    return LOS_OK;
}

VOID ItLosShell017(VOID)
{
    TEST_ADD_CASE("ItLosShell017", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_SHELL_LK */
