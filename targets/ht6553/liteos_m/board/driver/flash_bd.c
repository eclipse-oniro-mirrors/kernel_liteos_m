/*
 * littlefs block backend over the external SPI NOR (driver/spi_flash.c),
 * exported to applications through the LiteOS VFS at "/flash".
 *
 *   spi_flash_init() -> SpiFlashLittlefsMount() -> mount() -> VFS ->
 *   fs/littlefs/lfs_adapter.c -> LfsBd{Read,Write,Erase} -> spi_flash_*
 *
 * Partition layout (project decision):
 *   0x00200000 .. 0x00FFFFFF : 14MB, 4K blocks (3584 blocks)
 *   the first 2MB stay untouched for raw flash use / the flash self test.
 *
 * No auto-format: mounting an unformatted/invalid partition returns an
 * error. SpiFlashLittlefsFormat() must be called explicitly.
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "spi_flash.h"
#include "los_fs.h"
#include "lfs.h"
#include "los_printf.h"

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#define LFS_PART_OFFSET      0x00200000UL
#define LFS_PART_SIZE        (14UL * 1024UL * 1024UL)
#define LFS_BLOCK_SIZE       4096UL
#define LFS_BLOCK_COUNT      (LFS_PART_SIZE / LFS_BLOCK_SIZE)
#define LFS_DEV_NAME         "flash0"
#define LFS_PART_NAME        "flash0p0"
#define LFS_MOUNT_POINT      "/flash"

#define LFS_READ_SIZE        256U
#define LFS_PROG_SIZE        256U
#define LFS_CACHE_SIZE       512U
#define LFS_LOOKAHEAD_SIZE   32U
#define LFS_BLOCK_CYCLES     500

static int g_lfsPartRegistered;

/* ---------------- VFS partition callbacks ---------------- */

static int LfsBdRead(int partition, UINT32 *offset, void *buf, UINT32 size)
{
    (void)partition;
    if ((offset == NULL) || (buf == NULL) || (size == 0U)) {
        return -1;
    }
    return (spi_flash_read(*offset, (uint8_t *)buf, size) == (int)size) ? 0 : -1;
}

static int LfsBdWrite(int partition, UINT32 *offset, const void *buf, UINT32 size)
{
    (void)partition;
    if ((offset == NULL) || (buf == NULL) || (size == 0U)) {
        return -1;
    }
    return (spi_flash_write(*offset, (const uint8_t *)buf, size) == (int)size) ? 0 : -1;
}

static int LfsBdErase(int partition, UINT32 offset, UINT32 size)
{
    (void)partition;
    return (spi_flash_erase(offset, size) == 0) ? 0 : -1;
}

/* ---------------- littlefs probe callbacks ----------------
 * Used only to check that the partition really holds a littlefs image
 * before handing it to VFS. VFS's LfsMount formats on a failed mount, so
 * we must never call it for a blank/invalid volume (no-auto-format policy).
 */

static int LfsProbeRead(const struct lfs_config *c, lfs_block_t block,
                        lfs_off_t off, void *buf, lfs_size_t size)
{
    uint32_t addr = LFS_PART_OFFSET + (uint32_t)block * LFS_BLOCK_SIZE + (uint32_t)off;
    (void)c;
    return (spi_flash_read(addr, (uint8_t *)buf, size) == (int)size) ? 0 : LFS_ERR_IO;
}

static int LfsProbeWrite(const struct lfs_config *c, lfs_block_t block,
                         lfs_off_t off, const void *buf, lfs_size_t size)
{
    uint32_t addr = LFS_PART_OFFSET + (uint32_t)block * LFS_BLOCK_SIZE + (uint32_t)off;
    (void)c;
    return (spi_flash_write(addr, (const uint8_t *)buf, size) == (int)size) ? 0 : LFS_ERR_IO;
}

static int LfsProbeErase(const struct lfs_config *c, lfs_block_t block)
{
    uint32_t addr = LFS_PART_OFFSET + (uint32_t)block * LFS_BLOCK_SIZE;
    (void)c;
    return (spi_flash_erase(addr, LFS_BLOCK_SIZE) == 0) ? 0 : LFS_ERR_IO;
}

static int LfsProbeSync(const struct lfs_config *c)
{
    (void)c;
    return 0;
}

static void LfsFillProbeConfig(struct lfs_config *cfg)
{
    (void)memset(cfg, 0, sizeof(*cfg));
    cfg->read = LfsProbeRead;
    cfg->prog = LfsProbeWrite;
    cfg->erase = LfsProbeErase;
    cfg->sync = LfsProbeSync;
    cfg->read_size = LFS_READ_SIZE;
    cfg->prog_size = LFS_PROG_SIZE;
    cfg->block_size = LFS_BLOCK_SIZE;
    cfg->block_count = LFS_BLOCK_COUNT;
    cfg->cache_size = LFS_CACHE_SIZE;
    cfg->lookahead_size = LFS_LOOKAHEAD_SIZE;
    cfg->block_cycles = LFS_BLOCK_CYCLES;
}

static void LfsFillPartCfg(struct PartitionCfg *cfg)
{
    (void)memset(cfg, 0, sizeof(*cfg));
    cfg->readFunc = LfsBdRead;
    cfg->writeFunc = LfsBdWrite;
    cfg->eraseFunc = LfsBdErase;
    cfg->readSize = (int)LFS_READ_SIZE;
    cfg->writeSize = (int)LFS_PROG_SIZE;
    cfg->blockSize = (int)LFS_BLOCK_SIZE;
    cfg->blockCount = (int)LFS_BLOCK_COUNT;
    cfg->cacheSize = (int)LFS_CACHE_SIZE;
    cfg->partNo = 0;
    cfg->lookaheadSize = (int)LFS_LOOKAHEAD_SIZE;
    cfg->blockCycles = LFS_BLOCK_CYCLES;
}

static int LfsEnsurePartition(void)
{
    static int lengths[1];
    static int addrs[1];
    int ret;

    if (g_lfsPartRegistered) {
        return 0;
    }

    lengths[0] = (int)LFS_PART_SIZE;
    addrs[0] = (int)LFS_PART_OFFSET;
    ret = LOS_DiskPartition(LFS_DEV_NAME, "littlefs", lengths, addrs, 1);
    if (ret != 0) {
        printf("littlefs: LOS_DiskPartition(%s) failed (%d)\n", LFS_DEV_NAME, ret);
        return -1;
    }
    g_lfsPartRegistered = 1;
    return 0;
}

static int LfsProbeVolume(void)
{
    struct lfs_config cfg;
    lfs_t lfs;
    int ret;

    LfsFillProbeConfig(&cfg);
    ret = lfs_mount(&lfs, &cfg);
    if (ret == 0) {
        (void)lfs_unmount(&lfs);
    }
    return ret;
}

/* ---------------- public API ---------------- */

int SpiFlashLittlefsMount(void)
{
    struct PartitionCfg cfg;
    int ret;

    ret = LfsProbeVolume();
    if (ret != 0) {
        printf("littlefs: %s has no valid littlefs image (err %d), format it first\n",
               LFS_DEV_NAME, ret);
        return -1;
    }

    if (LfsEnsurePartition() != 0) {
        return -1;
    }

    LfsFillPartCfg(&cfg);
    ret = mount(NULL, LFS_MOUNT_POINT, "littlefs", 0, &cfg);
    if (ret != 0) {
        printf("littlefs: mount %s failed (%d)\n", LFS_MOUNT_POINT, ret);
        return -1;
    }

    printf("littlefs: mounted %s at %s (%u blocks of %u B)\n",
           LFS_DEV_NAME, LFS_MOUNT_POINT,
           (unsigned int)LFS_BLOCK_COUNT, (unsigned int)LFS_BLOCK_SIZE);
    return 0;
}

int SpiFlashLittlefsUmount(void)
{
    int ret = umount(LFS_MOUNT_POINT);

    if (ret != 0) {
        printf("littlefs: umount %s failed (%d)\n", LFS_MOUNT_POINT, ret);
        return -1;
    }
    return 0;
}

int SpiFlashLittlefsFormat(void)
{
    struct PartitionCfg cfg;
    int ret;

    if (LfsEnsurePartition() != 0) {
        return -1;
    }

    LfsFillPartCfg(&cfg);
    /*
     * Pass the literal address directly instead of a local
     * "char fsType[] = \"littlefs\"" copy: GCC copies such a local with
     * word loads from an odd-aligned rodata address, and the kernel runs
     * with CCR.UNALIGN_TRP=1 (LOSCFG_ARCH_UNALIGNED_EXC), so that copy
     * traps with an imprecise HardFault. LOS_PartitionFormat only reads it.
     */
    ret = LOS_PartitionFormat(LFS_PART_NAME, (char *)"littlefs", &cfg);
    if (ret != 0) {
        printf("littlefs: format %s failed (%d)\n", LFS_PART_NAME, ret);
        return -1;
    }

    printf("littlefs: %s formatted (%u blocks of %u B)\n",
           LFS_PART_NAME, (unsigned int)LFS_BLOCK_COUNT, (unsigned int)LFS_BLOCK_SIZE);
    return 0;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif

#endif /* LOSCFG_FS_VFS && LOSCFG_FS_LITTLEFS */
