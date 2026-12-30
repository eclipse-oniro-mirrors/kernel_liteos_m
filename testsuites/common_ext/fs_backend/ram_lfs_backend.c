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

/*
 * ram_lfs_backend.c pattern of mounting and unmounting the TEST_ROOT volume per suite).
 *
 * The board product mounts no file system by default (LOSCFG_FS_LITTLEFS off), so the FS and stdio cases
 * reach the file system through TEST_ROOT="/littlefs". When the product enables LOSCFG_FS_LITTLEFS this
 * file provides the strong TestFsVolumeEnsure/Release symbols (posix_test.c:96 has weak defaults) that
 * PosixStdioFuncTest() and PosixFsFuncTest() call at their start and end: mounted while the suite runs,
 * unmounted and freed afterwards, with no footprint outside the suite. Without littlefs the strong
 * symbols degrade to returning 0.
 *
 * The backend is a RAM flash so that test writes never touch the real flash. The volume is mounted lazily
 * by the first TestFsVolumeEnsure and released by TestFsVolumeRelease; it must not stay resident because
 * the test heap on the physical board has only about 42 KB left in the pthread domain, and a resident
 * volume squeezes the 8 KB thread stacks. The volume is cleared to 0xFF before every mount so that
 * LfsMount falls back to formatting, and it is allocated lazily from the kernel heap.
 */

/* Test code only (testsuites): the RAM littlefs backend for the board product. It is built for the
 * physical board only; the emulator mounts /littlefs from the board fs_init.c, and the wearable SoC
 * provides the same symbols from its own board/ram_lfs_backend.c. */
#if defined(LOSCFG_TEST) && defined(LOSCFG_PLATFORM_WS63_M)

#include <errno.h>
#include <string.h>

#include "los_fs.h"
#include "los_printf.h"
#include "securec.h"

#define RAM_LFS_BLOCK_SIZE   2048U
#define RAM_LFS_BLOCK_COUNT  24U /* 48 KB in 2 KB blocks (22 data blocks): the shell vfs cases need about
                                  * 12-16 directory blocks and the FS domain about 6; 32 KB / 16 blocks ran
                                  * out of space. The volume is mounted lazily and really freed, so the
                                  * heap headroom matches the no-volume baseline. */
#define RAM_LFS_DISK_BYTES   (RAM_LFS_BLOCK_SIZE * RAM_LFS_BLOCK_COUNT)
#define RAM_LFS_DEV_NAME     "ram0"
#define RAM_LFS_MOUNT_POINT  "/littlefs"

static UINT8 *g_ramLfsDisk;
static int g_ramLfsDiskRegistered;
static int g_ramLfsMounted;
static UINT32 g_ramLfsBlocks = RAM_LFS_BLOCK_COUNT;

void RamLfsSetBlocks(UINT32 blocks)
{
    if ((blocks >= 4U) && (blocks <= 64U)) {
        g_ramLfsBlocks = blocks;
    }
}

static int RamLfsRead(int partition, UINT32 *offset, void *buf, UINT32 size)
{
    (void)partition;
    if (memcpy_s(buf, size, g_ramLfsDisk + *offset, size) != EOK) {
        return -1;
    }
    return 0;
}

static int RamLfsWrite(int partition, UINT32 *offset, const void *buf, UINT32 size)
{
    (void)partition;
    if (memcpy_s(g_ramLfsDisk + *offset, size, buf, size) != EOK) {
        return -1;
    }
    return 0;
}

static int RamLfsErase(int partition, UINT32 offset, UINT32 size)
{
    (void)partition;
    if (memset_s(g_ramLfsDisk + offset, size, 0xFF, size) != EOK) {
        return -1;
    }
    return 0;
}

static void RamLfsHeapStat(const char *tag)
{
#ifdef LOSCFG_TEST
    LOS_MEM_POOL_STATUS memInfo = {0};
    if (LOS_MemInfoGet((VOID *)OS_SYS_MEM_ADDR, &memInfo) == LOS_OK) {
        PRINTK("ram_lfs[%s]: pool free=%u maxNode=%u\n", tag,
               (UINT32)memInfo.totalFreeSize, (UINT32)memInfo.maxFreeNodeSize);
    }
#endif
}

int TestFsVolumeEnsure(void)
{
    static int lengths[1];
    static int addrs[1];
    struct PartitionCfg cfg;
    int ret;

#ifndef LOSCFG_FS_LITTLEFS
    return 0;
#endif

    if (g_ramLfsMounted) {
        return 0;
    }
    RamLfsHeapStat("ensure-begin");

    if (g_ramLfsDisk == NULL) {
        g_ramLfsDisk = (UINT8 *)LOS_MemAlloc((VOID *)OS_SYS_MEM_ADDR, RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks);
        if (g_ramLfsDisk == NULL) {
            PRINTK("ram_lfs: alloc %u bytes failed\n", (UINT32)(RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks));
            return -1;
        }
    }

    if (memset_s(g_ramLfsDisk, RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks, 0xFF,
                  RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks) != EOK) {
        return -1;
    }

    if (!g_ramLfsDiskRegistered) {
        lengths[0] = (int)(RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks);
        addrs[0] = 0;
        ret = LOS_DiskPartition(RAM_LFS_DEV_NAME, "littlefs", lengths, addrs, 1);
        if (ret != 0) {
            return ret;
        }
        g_ramLfsDiskRegistered = 1;
    }

    (void)memset_s(&cfg, sizeof(cfg), 0, sizeof(cfg));
    cfg.readFunc = RamLfsRead;
    cfg.writeFunc = RamLfsWrite;
    cfg.eraseFunc = RamLfsErase;
    cfg.readSize = 256;
    cfg.writeSize = 256;
    cfg.blockSize = (int)RAM_LFS_BLOCK_SIZE;
    cfg.blockCount = (int)g_ramLfsBlocks;
    cfg.cacheSize = 256;
    cfg.partNo = 0;
    cfg.lookaheadSize = 16;
    cfg.blockCycles = 1000;

    ret = mount(NULL, RAM_LFS_MOUNT_POINT, "littlefs", 0, &cfg);
    if (ret != 0) {
        PRINTK("ram_lfs: mount %s ret=%d errno=%d\n", RAM_LFS_MOUNT_POINT, ret, errno);
        return -1;
    }

    g_ramLfsMounted = 1;
    RamLfsHeapStat("ensure-end");
    PRINTK("ram_lfs: %s mounted (%uKB ram disk)\n", RAM_LFS_MOUNT_POINT,
        (UINT32)(RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks / 1024U));
    return 0;
}

int TestFsVolumeRelease(void)
{
    int ret;

    if (!g_ramLfsMounted) {
        PRINTK("ram_lfs[release]: not mounted\n");
        return 0;
    }
    RamLfsHeapStat("release-begin");

    ret = umount(RAM_LFS_MOUNT_POINT);
    if (ret != 0) {
        PRINTK("ram_lfs: umount %s ret=%d errno=%d\n", RAM_LFS_MOUNT_POINT, ret, errno);
        return -1;
    }

    g_ramLfsMounted = 0;

    if (LOS_MemFree((VOID *)OS_SYS_MEM_ADDR, g_ramLfsDisk) != LOS_OK) {
        PRINTK("ram_lfs: free disk failed\n");
        return -1;
    }
    g_ramLfsDisk = NULL;
    RamLfsHeapStat("release-end");
    return 0;
}

#endif
