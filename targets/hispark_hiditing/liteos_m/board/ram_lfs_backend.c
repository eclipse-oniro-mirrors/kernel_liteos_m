/*
 * RAM littlefs test backend for hispark_hiditing_testsuits.
 *
 * FS/stdio cases access TEST_ROOT ("/littlefs"). This file provides the strong
 * TestFsVolumeEnsure/Release hooks that mount the volume around
 * PosixStdioFuncTest()/PosixFsFuncTest() and release it afterwards.
 *
 * A RAM virtual flash is used instead of NOR: both firmware images share one
 * NOR chip, so test writes would corrupt the product volumes. The disk body is
 * allocated from the kernel heap on demand and erased to 0xFF before each
 * mount, so LfsMount falls back to format and every suite starts clean. The
 * 2048 B block geometry (24 blocks, 48 KB) fits the heap budget and covers the
 * shell, FS and stdio suites.
 *
 * Only one RAM backend is registered on this board. Block backends are per
 * mount point, so several littlefs mounts can coexist; sharing the board with
 * the product NOR/NAND volumes is a board decision, not an adapter limit.
 */

#ifdef LOSCFG_TEST

#include <errno.h>
#include <string.h>

#include "los_fs.h"
#include "los_printf.h"
#include "securec.h"

#define RAM_LFS_BLOCK_SIZE   2048U
#define RAM_LFS_BLOCK_COUNT  24U /* 48KB/22 数据块默认几何(同 ws63): shell 012-014 具具
                                  * (~14-22 目录块,含 cp 深路径)与 FS/stdio 域(~6 块)共用;
                                  * 128KB(32×4096) 旧几何在 ~180KB 堆上单块申请失败(见文件头注) */
#define RAM_LFS_BLOCK_MAX    64U /* 域级盘几何上限: Shell015 需 ~36 块(17 mkdir×每目录 2 元数据块)
                                  * 由 It_los_shell.c 按域上调至 40 块/80KB(套件结束复位默认几何) */
#define RAM_LFS_DEV_NAME     "ram0"
#define RAM_LFS_MOUNT_POINT  "/littlefs"

static UINT8 *g_ramLfsDisk;
static int g_ramLfsDiskRegistered;
static int g_ramLfsMounted;
static UINT32 g_ramLfsBlocks = RAM_LFS_BLOCK_COUNT;

void RamLfsSetBlocks(UINT32 blocks)
{
    if ((blocks >= 4U) && (blocks <= RAM_LFS_BLOCK_MAX)) {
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

int TestFsVolumeEnsure(void)
{
    static int lengths[1];
    static int addrs[1];
    struct PartitionCfg cfg;
    int ret;

    if (g_ramLfsMounted) {
        return 0;
    }

    if (g_ramLfsDisk == NULL) {
        g_ramLfsDisk = (UINT8 *)LOS_MemAlloc((VOID *)OS_SYS_MEM_ADDR,
                                             RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks);
        if (g_ramLfsDisk == NULL) {
            PRINTK("ram_lfs: alloc %u bytes failed\n", (UINT32)(RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks));
            return -1;
        }
    }

    /* 干净盘：全 0xFF → 无 superblock → LfsMount 内部 format 兜底后挂载成功 */
    if (memset_s(g_ramLfsDisk, RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks, 0xFF,
                 RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks) != EOK) {
        return -1;
    }

    if (!g_ramLfsDiskRegistered) {
        lengths[0] = (int)(RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks);
        addrs[0] = 0; /* 分区起始偏移：块回调直接以 offset 索引盘体 */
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
    cfg.readSize = 256; /* 256, qemu fs_init.c 同款：小 cache 控制挂载内存。
                         * 注(cache 4096 实验结论,XTS_FS_RAMDISK_PLAN.md 6.6):
                         * 大 cache 使 littlefs 每次元数据提交整块填充,擦除次数
                         * 13→72/轮、墙钟反而变慢,故保持 256。 */
    cfg.writeSize = 256;
    cfg.blockSize = (int)RAM_LFS_BLOCK_SIZE;
    cfg.blockCount = (int)g_ramLfsBlocks;
    cfg.cacheSize = 256;
    cfg.partNo = 0;
    cfg.lookaheadSize = 16; /* 16, qemu fs_init.c 同款 */
    cfg.blockCycles = 1000; /* 1000, RAM 盘无磨损语义，取 qemu 同款 */

    ret = mount(NULL, RAM_LFS_MOUNT_POINT, "littlefs", 0, &cfg);
    if (ret != 0) {
        return -1;
    }

    g_ramLfsMounted = 1;
    PRINTK("ram_lfs: %s mounted (%uKB ram disk)\n", RAM_LFS_MOUNT_POINT,
        (UINT32)(RAM_LFS_BLOCK_SIZE * g_ramLfsBlocks / 1024U));
    return 0;
}

int TestFsVolumeRelease(void)
{
    int ret;

    if (!g_ramLfsMounted) {
        return 0;
    }

    ret = umount(RAM_LFS_MOUNT_POINT);
    if (ret != 0) {
        PRINTK("ram_lfs: umount %s ret=%d errno=%d\n", RAM_LFS_MOUNT_POINT, ret, errno);
        return -1;
    }

    g_ramLfsMounted = 0;

    /* 归还盘体，套件外零占用；设备表注册项（几十字节）保留供下次挂载复用 */
    if (LOS_MemFree((VOID *)OS_SYS_MEM_ADDR, g_ramLfsDisk) != LOS_OK) {
        PRINTK("ram_lfs: free disk failed\n");
        return -1;
    }
    g_ramLfsDisk = NULL;
    return 0;
}

#endif /* LOSCFG_TEST */
