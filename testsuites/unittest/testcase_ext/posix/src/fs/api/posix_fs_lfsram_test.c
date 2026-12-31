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


#include "posix_fs_test.h"
#include "los_fs.h"
#include <sys/statfs.h>
#ifdef LOSCFG_SUPPORT_LITTLEFS
#include "lfs.h"
#endif

extern int TestFsVolumeEnsure(void);

#define LFSRAM_DEV_BLOCKS       64
#define LFSRAM_BLOCK_SIZE       512
#define LFSRAM_BIG_BLOCKS       8
#define LFSRAM_BIG_BLOCK_SIZE   4096
#define LFSRAM_DEV_SIZE         (LFSRAM_DEV_BLOCKS * LFSRAM_BLOCK_SIZE)
#define LFSRAM_IO_SIZE          64
#define LFSRAM_BIG_IO_SIZE      256
#define LFSRAM_EXHAUST_CAP      512
#define LFSRAM_SPLIT_FILES      40
#define LFSRAM_REWRITE_TIMES    30
#define LFSRAM_BUF_LEN          1024
#define LFSRAM_RW_BUF_LEN       (LFSRAM_BUF_LEN * 2)
#define LFSRAM_BAD_PARTNO       5
#define LFSRAM2_DEV_BLOCKS      16      /* second backend: 16 * 512 = 8 KB */
#define LFSRAM2_DEV_SIZE        (LFSRAM2_DEV_BLOCKS * LFSRAM_BLOCK_SIZE)

static UINT8 *g_lfsRamDev = NULL;
static char *g_lfsRamBuf = NULL;
static volatile UINT32 g_lfsRamErrMask = 0;
static volatile UINT32 g_lfsRamVerifyFail = 0;


static int LfsRamRead(int partition, UINT32 *offset, void *buf, UINT32 size)
{
    (void)partition;
    if ((*offset > ((UINT32)LFSRAM_DEV_SIZE)) || (size > ((UINT32)LFSRAM_DEV_SIZE) - *offset)) {
        return -1;
    }
    if (g_lfsRamErrMask & 0x1) {
        return -1;
    }
    (void)memcpy_s(buf, size, g_lfsRamDev + *offset, size);
    return 0;
}

static int LfsRamWrite(int partition, UINT32 *offset, const void *buf, UINT32 size)
{
    (void)partition;
    if ((*offset > ((UINT32)LFSRAM_DEV_SIZE)) || (size > ((UINT32)LFSRAM_DEV_SIZE) - *offset)) {
        return -1;
    }
    if (g_lfsRamErrMask & 0x2) {
        return -1;
    }
    (void)memcpy_s(g_lfsRamDev + *offset, size, buf, size);
    return 0;
}

static int LfsRamErase(int partition, UINT32 offset, UINT32 size)
{
    (void)partition;
    if ((offset > ((UINT32)LFSRAM_DEV_SIZE)) || (size > ((UINT32)LFSRAM_DEV_SIZE) - offset)) {
        return -1;
    }
    if (g_lfsRamErrMask & 0x4) {
        return -1;
    }
    (void)memset_s(g_lfsRamDev + offset, size, 0, size);
    return 0;
}

static void LfsRamFillCfg(struct PartitionCfg *cfg, int partNo, int blockCount)
{
    (void)memset_s(cfg, sizeof(*cfg), 0, sizeof(*cfg));
    cfg->partNo = partNo;
    cfg->blockSize = LFSRAM_BLOCK_SIZE;
    cfg->blockCount = blockCount;
    cfg->readSize = LFSRAM_IO_SIZE;
    cfg->writeSize = LFSRAM_IO_SIZE;
    cfg->cacheSize = LFSRAM_IO_SIZE;
    cfg->lookaheadSize = 8;
    cfg->blockCycles = 2;
    cfg->readFunc = LfsRamRead;
    cfg->writeFunc = LfsRamWrite;
    cfg->eraseFunc = LfsRamErase;
}

static void LfsRamFillBigCfg(struct PartitionCfg *cfg)
{
    (void)memset_s(cfg, sizeof(*cfg), 0, sizeof(*cfg));
    cfg->partNo = 0;
    cfg->blockSize = LFSRAM_BIG_BLOCK_SIZE;
    cfg->blockCount = LFSRAM_BIG_BLOCKS;
    cfg->readSize = LFSRAM_BIG_IO_SIZE;
    cfg->writeSize = LFSRAM_BIG_IO_SIZE;
    cfg->cacheSize = LFSRAM_BIG_IO_SIZE;
    cfg->lookaheadSize = 8;
    cfg->blockCycles = 500;
    cfg->readFunc = LfsRamRead;
    cfg->writeFunc = LfsRamWrite;
    cfg->eraseFunc = LfsRamErase;
}

/*
 * Second backend: an 8 KB RAM disk independent of g_lfsRamDev, used to verify
 * that block backends are isolated per mount point.
 */
static UINT8 *g_lfsRamDev2 = NULL;

static int LfsRam2Read(int partition, UINT32 *offset, void *buf, UINT32 size)
{
    (void)partition;
    if ((*offset > ((UINT32)LFSRAM2_DEV_SIZE)) || (size > ((UINT32)LFSRAM2_DEV_SIZE) - *offset)) {
        return -1;
    }
    (void)memcpy_s(buf, size, g_lfsRamDev2 + *offset, size);
    return 0;
}

static int LfsRam2Write(int partition, UINT32 *offset, const void *buf, UINT32 size)
{
    (void)partition;
    if ((*offset > ((UINT32)LFSRAM2_DEV_SIZE)) || (size > ((UINT32)LFSRAM2_DEV_SIZE) - *offset)) {
        return -1;
    }
    (void)memcpy_s(g_lfsRamDev2 + *offset, size, buf, size);
    return 0;
}

static int LfsRam2Erase(int partition, UINT32 offset, UINT32 size)
{
    (void)partition;
    if ((offset > ((UINT32)LFSRAM2_DEV_SIZE)) || (size > ((UINT32)LFSRAM2_DEV_SIZE) - offset)) {
        return -1;
    }
    (void)memset_s(g_lfsRamDev2 + offset, size, 0, size);
    return 0;
}

/* Build the mount config of the second backend */
static void LfsRamFillCfg2(struct PartitionCfg *cfg, int partNo, int blockCount)
{
    (void)memset_s(cfg, sizeof(*cfg), 0, sizeof(*cfg));
    cfg->partNo = partNo;
    cfg->blockSize = LFSRAM_BLOCK_SIZE;
    cfg->blockCount = blockCount;
    cfg->readSize = LFSRAM_IO_SIZE;
    cfg->writeSize = LFSRAM_IO_SIZE;
    cfg->cacheSize = LFSRAM_IO_SIZE;
    cfg->lookaheadSize = 8;   /* 8 lookahead words */
    cfg->blockCycles = 500;   /* 500: high wear threshold */
    cfg->readFunc = LfsRam2Read;
    cfg->writeFunc = LfsRam2Write;
    cfg->eraseFunc = LfsRam2Erase;
}

/* Corrupt one block of the RAM disk */
static void LfsRamCorruptBlock(int block, int blockSize)
{
    UINT32 addr = (UINT32)block * (UINT32)blockSize;
    g_lfsRamDev[addr + 8] ^= 0xFF;
    g_lfsRamDev[addr + 9] ^= 0xFF;
}

#ifdef LOSCFG_SUPPORT_LITTLEFS
static lfs_t g_lfsRamDl;
static struct lfs_config g_lfsRamDlCfg;
static bool g_lfsRamDlMounted = false;

static int LfsRamDlTeardown(void)
{
    if (!g_lfsRamDlMounted) {
        return 0;
    }
    g_lfsRamDlMounted = false;
    return lfs_unmount(&g_lfsRamDl);
}

static int LfsRamDlRead(const struct lfs_config *c, lfs_block_t block,
                        lfs_off_t off, void *buf, lfs_size_t size)
{
    UINT32 pos = (UINT32)block * c->block_size + off;

    if ((pos + size) > (UINT32)((UINT32)LFSRAM_DEV_SIZE)) {
        return LFS_ERR_INVAL;
    }
    if (g_lfsRamErrMask & 0x1) {
        return LFS_ERR_IO;
    }
    (void)memcpy_s(buf, size, g_lfsRamDev + pos, size);
    return 0;
}

static int LfsRamDlWrite(const struct lfs_config *c, lfs_block_t block,
                         lfs_off_t off, const void *buf, lfs_size_t size)
{
    UINT32 pos = (UINT32)block * c->block_size + off;

    if ((pos + size) > (UINT32)((UINT32)LFSRAM_DEV_SIZE)) {
        return LFS_ERR_INVAL;
    }
    if (g_lfsRamErrMask & 0x2) {
        return LFS_ERR_IO;
    }
    (void)memcpy_s(g_lfsRamDev + pos, size, buf, size);
    if (g_lfsRamVerifyFail) {
        g_lfsRamDev[pos] ^= 0xFF;
        g_lfsRamVerifyFail = 0;
    }
    return 0;
}

static int LfsRamDlErase(const struct lfs_config *c, lfs_block_t block)
{
    UINT32 pos = (UINT32)block * c->block_size;

    if ((pos + c->block_size) > (UINT32)((UINT32)LFSRAM_DEV_SIZE)) {
        return LFS_ERR_INVAL;
    }
    if (g_lfsRamErrMask & 0x4) {
        return LFS_ERR_IO;
    }
    (void)memset_s(g_lfsRamDev + pos, c->block_size, 0, c->block_size);
    return 0;
}

static int LfsRamDlSync(const struct lfs_config *c)
{
    (void)c;
    return 0;
}

static int LfsRamDlSetup(bool format, lfs_size_t blockSize,
                         lfs_size_t blockCount, lfs_size_t compactThresh)
{
    int err;
    lfs_size_t ioSize = blockSize / 8;

    (void)LfsRamDlTeardown();

    (void)memset_s(&g_lfsRamDlCfg, sizeof(g_lfsRamDlCfg), 0, sizeof(g_lfsRamDlCfg));
    g_lfsRamDlCfg.read = LfsRamDlRead;
    g_lfsRamDlCfg.prog = LfsRamDlWrite;
    g_lfsRamDlCfg.erase = LfsRamDlErase;
    g_lfsRamDlCfg.sync = LfsRamDlSync;
    g_lfsRamDlCfg.read_size = ioSize;
    g_lfsRamDlCfg.prog_size = ioSize;
    g_lfsRamDlCfg.block_size = blockSize;
    g_lfsRamDlCfg.block_count = blockCount;
    g_lfsRamDlCfg.cache_size = ioSize;
    g_lfsRamDlCfg.lookahead_size = 8;
    g_lfsRamDlCfg.block_cycles = 2;
    g_lfsRamDlCfg.compact_thresh = compactThresh;

    if (format) {
        err = lfs_format(&g_lfsRamDl, &g_lfsRamDlCfg);
        if (err != 0) {
            return err;
        }
    }
    err = lfs_mount(&g_lfsRamDl, &g_lfsRamDlCfg);
    g_lfsRamDlMounted = (err == 0);
    return err;
}

static int LfsRamDlCountCb(void *data, lfs_block_t block)
{
    (void)block;
    if (data != NULL) {
        (*(int *)data)++;
    }
    return 0;
}

static int LfsRamDlFailCb(void *data, lfs_block_t block)
{
    (void)data;
    (void)block;
    return LFS_ERR_IO;
}
#endif

/* @brief Tests TestFsLfsRamUmountRoot. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamUmountRoot, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    struct stat st = { 0 };

    /* Precondition: ensure the root volume is mounted; the case is self-contained. */
    (void)TestFsVolumeEnsure();

    for (fd = 3; fd < 256; fd++) {
        (void)close(fd);
    }

    fd = open(TEST_ROOT "/umf", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = umount(TEST_ROOT);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = umount(TEST_ROOT);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = stat(TEST_ROOT, &st);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    (void)unlink(TEST_ROOT "/umf");

    {
        extern int TestFsVolumeEnsure(void);
        ret = TestFsVolumeEnsure();
        ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    }
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamDiskPartition. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamDiskPartition, Function | MediumTest | Level1)
{
    int ret;
    int lengthArray[1] = { LFSRAM_DEV_SIZE };
    int addrArray[1] = { 0 };

    ret = LOS_DiskPartition("flash9", "littlefs", lengthArray, addrArray, 1);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, -EEXIST, errno);
    }

    ret = LOS_DiskPartition("flash9", "littlefs", lengthArray, addrArray, 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, -EEXIST, errno);

    ret = LOS_DiskPartition("flash8", "littlefs", lengthArray, NULL, 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, -EFAULT, errno);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamMountFormatFallback. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamMountFormatFallback, Function | MediumTest | Level1)
{
    int ret;
    g_lfsRamErrMask = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    int fd;
    char *buf = g_lfsRamBuf;
    struct PartitionCfg cfg;

    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);

    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open("/lfsram/fallback", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "fallback", strlen("fallback"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("fallback"), ret);
    ret = lseek(fd, 0, SEEK_SET);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = read(fd, buf, strlen("fallback"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("fallback"), ret);
    ICUNIT_ASSERT_EQUAL(memcmp(buf, "fallback", strlen("fallback")), 0, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsram/fallback", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("fallback"), ret);
    (void)close(fd);
    (void)unlink("/lfsram/fallback");

    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamMountCorrupt. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamMountCorrupt, Function | MediumTest | Level1)
{
    int ret;
    g_lfsRamErrMask = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);

    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)close(open("/lfsram/keep", O_CREAT | O_WRONLY, 0666));
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    LfsRamCorruptBlock(0, LFSRAM_BLOCK_SIZE);
    LfsRamCorruptBlock(1, LFSRAM_BLOCK_SIZE);
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = stat("/lfsram/keep", NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)close(open("/lfsram/keep2", O_CREAT | O_WRONLY, 0666));
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    LfsRamCorruptBlock(2, LFSRAM_BLOCK_SIZE);
    LfsRamCorruptBlock(3, LFSRAM_BLOCK_SIZE);
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamMountFail. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamMountFail, Function | MediumTest | Level1)
{
    int ret;
    g_lfsRamErrMask = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);

    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    g_lfsRamErrMask = 0x4;
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_lfsRamErrMask = 0;

    LfsRamFillCfg(&cfg, LFSRAM_BAD_PARTNO, LFSRAM_DEV_BLOCKS);
    ret = mount(NULL, "/lfsram2", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamExhaustion. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamExhaustion, Function | MediumTest | Level1)
{
    int ret;
    g_lfsRamErrMask = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    int fd;
    int i;
    int full = 0;
    char *buf = g_lfsRamBuf;
    struct PartitionCfg cfg;

    LfsRamFillBigCfg(&cfg);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'E', LFSRAM_RW_BUF_LEN);
    fd = open("/lfsram/exh", O_CREAT | O_TRUNC | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    for (i = 0; i < LFSRAM_EXHAUST_CAP; i++) {
        ret = write(fd, buf, LFSRAM_RW_BUF_LEN);
        if (ret == -1) {
            full = 1;
            break;
        }
        ICUNIT_GOTO_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret, EXIT);
    }
    ICUNIT_GOTO_EQUAL(full, 1, full, EXIT);
    (void)close(fd);

    fd = open("/lfsram/exh2", O_CREAT | O_TRUNC | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    full = 0;
    for (i = 0; i < LFSRAM_EXHAUST_CAP; i++) {
        ret = write(fd, buf, LFSRAM_RW_BUF_LEN);
        if (ret == -1) {
            full = 1;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(full, 1, full);
    (void)close(fd);

    ret = unlink("/lfsram/exh");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = unlink("/lfsram/exh2");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsram/exh3", O_CREAT | O_TRUNC | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_ASSERT_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret);
    (void)close(fd);

EXIT:
    (void)unlink("/lfsram/exh");
    (void)unlink("/lfsram/exh2");
    (void)unlink("/lfsram/exh3");
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamDirSplit. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamDirSplit, Function | MediumTest | Level1)
{
    int ret;
    g_lfsRamErrMask = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    int fd;
    int i;
    int cnt = 0;
    char path[PATH_MAX];
    char name[64];
    DIR *dir = NULL;
    struct dirent *entry = NULL;
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = mkdir("/lfsram/bigdir", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    for (i = 0; i < LFSRAM_SPLIT_FILES; i++) {
        ret = snprintf_s(name, sizeof(name), sizeof(name) - 1,
                         "splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        ICUNIT_ASSERT_EQUAL(ret > 0, 1, ret);
        ret = snprintf_s(path, sizeof(path), sizeof(path) - 1, "/lfsram/bigdir/%s", name);
        ICUNIT_ASSERT_EQUAL(ret > 0, 1, ret);
        fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
        ret = write(fd, "split", strlen("split"));
        ICUNIT_GOTO_EQUAL(ret, (int)strlen("split"), ret, EXIT);
        (void)close(fd);
    }

    for (i = 0; i < LFSRAM_SPLIT_FILES; i += 2) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "/lfsram/bigdir/splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        (void)unlink(path);
    }
    for (i = 0; i < LFSRAM_SPLIT_FILES; i += 4) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "/lfsram/bigdir/splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        fd = open(path, O_CREAT | O_WRONLY, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
        (void)close(fd);
    }

    dir = opendir("/lfsram/bigdir");
    ICUNIT_GOTO_NOT_EQUAL(dir, NULL, dir, EXIT);
    while ((entry = readdir(dir)) != NULL) {
        if ((strcmp(entry->d_name, ".") == 0) || (strcmp(entry->d_name, "..") == 0)) {
            continue;
        }
        cnt++;
    }
    (void)closedir(dir);
    ICUNIT_ASSERT_EQUAL(cnt, 30, cnt); /* 30 = 40-20+10 */

    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

EXIT:
    for (i = 0; i < LFSRAM_SPLIT_FILES; i++) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "/lfsram/bigdir/splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        (void)unlink(path);
    }
    (void)rmdir("/lfsram/bigdir");
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamRelocate. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamRelocate, Function | MediumTest | Level1)
{
    int ret;
    g_lfsRamErrMask = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    int fd;
    int i;
    char *buf = g_lfsRamBuf;
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'R', LFSRAM_RW_BUF_LEN);
    for (i = 0; i < LFSRAM_REWRITE_TIMES; i++) {
        fd = open("/lfsram/reloc", O_CREAT | O_TRUNC | O_RDWR, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
        ret = write(fd, buf, LFSRAM_RW_BUF_LEN);
        ICUNIT_GOTO_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret, EXIT);
        ret = lseek(fd, 0, SEEK_SET);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
        ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
        ICUNIT_GOTO_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret, EXIT);
        ret = close(fd);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }

    fd = open("/lfsram/reloc", O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret, EXIT);
    ICUNIT_GOTO_EQUAL(buf[0], 'R', buf[0], EXIT);
    (void)close(fd);

EXIT:
    (void)unlink("/lfsram/reloc");
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamWriteFail. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamWriteFail, Function | MediumTest | Level1)
{
    int ret;
    g_lfsRamErrMask = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    int fd;
    char *buf = g_lfsRamBuf;
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open("/lfsram/bbf", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'W', LFSRAM_RW_BUF_LEN);
    g_lfsRamErrMask = 0x2;
    ret = write(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    g_lfsRamErrMask = 0x1;
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_lfsRamErrMask = 0;

    ret = write(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_ASSERT_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret);
    g_lfsRamErrMask = 0x2;
    ret = fsync(fd);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_lfsRamErrMask = 0;

    ret = write(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_ASSERT_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = unlink("/lfsram/bbf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamFormatOps. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamFormatOps, Function | MediumTest | Level1)
{
    int ret;
    g_lfsRamErrMask = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = LOS_PartitionFormat("/lfsram", "littlefs", &cfg);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);

    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    g_lfsRamErrMask = 0x4;
    ret = LOS_PartitionFormat("/lfsram", "littlefs", &cfg);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_lfsRamErrMask = 0;

    ret = LOS_PartitionFormat("/lfsram", "littlefs", &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)close(open("/lfsram/fmtf", O_CREAT | O_WRONLY, 0666));
    (void)unlink("/lfsram/fmtf");
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamRdonlyMount. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamRdonlyMount, Function | MediumTest | Level1)
{
    int ret;
    g_lfsRamErrMask = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    int fd;
    char buf[8] = { 0 };
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsro", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsro/rof", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "ro", 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/lfsro");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mount(NULL, "/lfsro", "littlefs", MS_RDONLY, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open("/lfsro/rof", O_WRONLY);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(errno, EACCES, errno);
    fd = open("/lfsro/newf", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);

    fd = open("/lfsro/rof", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = read(fd, buf, 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ret = ftruncate(fd, 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = fsync(fd);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = umount("/lfsro");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = stat("/lfsro/rof", NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamRenameCrossDir. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamRenameCrossDir, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char buf[32];
    struct stat st = { 0 };
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    (void)umount("/lfsram2");
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mkdir("/lfsram/d1", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = mkdir("/lfsram/d2", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsram/d1/f", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "renameDATA", strlen("renameDATA"));
    ICUNIT_GOTO_EQUAL(ret, (int)strlen("renameDATA"), ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = rename("/lfsram/d1/f", "/lfsram/d2/g");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat("/lfsram/d1/f", &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ret = stat("/lfsram/d2/g", &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((int)st.st_size, (int)strlen("renameDATA"), (int)st.st_size, EXIT);

    ret = mkdir("/lfsram/d2/sub", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = rename("/lfsram/d2/g", "/lfsram/d2/sub");
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EISDIR, errno, EXIT);
    ret = rename("/lfsram/d2/sub", "/lfsram/d2/g");
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOTDIR, errno, EXIT);
    fd = open("/lfsram/d2/sub/inner", O_CREAT | O_WRONLY, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (void)close(fd);
    ret = rename("/lfsram/d1", "/lfsram/d2/sub");
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOTEMPTY, errno, EXIT);
    (void)unlink("/lfsram/d2/sub/inner");
    ret = rename("/lfsram/d2/g", "/lfsram/d2/gg/");
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOTDIR, errno, EXIT);

    ret = mkdir("/lfsram/d2/emptyd", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open("/lfsram/d1/keep", O_CREAT | O_WRONLY, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "keep", strlen("keep"));
    ICUNIT_GOTO_EQUAL(ret, (int)strlen("keep"), ret, EXIT);
    (void)close(fd);
    ret = rename("/lfsram/d1", "/lfsram/d2/emptyd");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat("/lfsram/d2/emptyd/keep", &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat("/lfsram/d1", &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    fd = open("/lfsram/d2/b1", O_CREAT | O_WRONLY, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "one", strlen("one"));
    ICUNIT_GOTO_EQUAL(ret, (int)strlen("one"), ret, EXIT);
    (void)close(fd);
    fd = open("/lfsram/d2/b2", O_CREAT | O_WRONLY, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "two2", strlen("two2"));
    ICUNIT_GOTO_EQUAL(ret, (int)strlen("two2"), ret, EXIT);
    (void)close(fd);
    ret = rename("/lfsram/d2/b2", "/lfsram/d2/b1");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat("/lfsram/d2/b2", &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    fd = open("/lfsram/d2/b1", O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (void)memset_s(buf, sizeof(buf), 0, sizeof(buf));
    ret = read(fd, buf, sizeof(buf));
    ICUNIT_GOTO_EQUAL(ret, (int)strlen("two2"), ret, EXIT);
    ret = strcmp(buf, "two2");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (void)close(fd);

    ret = umount("/lfsram");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat("/lfsram/d2/g", &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat("/lfsram/d2/emptyd/keep", &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    (void)close(fd);
    (void)unlink("/lfsram/d2/sub/inner");
    (void)unlink("/lfsram/d2/emptyd/keep");
    (void)unlink("/lfsram/d2/keep");
    (void)unlink("/lfsram/d2/b1");
    (void)unlink("/lfsram/d2/b2");
    (void)unlink("/lfsram/d2/g");
    (void)unlink("/lfsram/d1/f");
    (void)unlink("/lfsram/d1/keep");
    (void)rmdir("/lfsram/d2/emptyd");
    (void)rmdir("/lfsram/d2/sub");
    (void)rmdir("/lfsram/d2");
    (void)rmdir("/lfsram/d1");
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamMkdirInSplitDir. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamMkdirInSplitDir, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    int i;
    int cnt = 0;
    char path[PATH_MAX];
    char name[64];
    char *buf = g_lfsRamBuf;
    DIR *dir = NULL;
    struct dirent *entry = NULL;
    struct stat st = { 0 };
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    (void)umount("/lfsram2");
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = mkdir("/lfsram/bigdir", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    for (i = 0; i < LFSRAM_SPLIT_FILES; i++) {
        ret = snprintf_s(name, sizeof(name), sizeof(name) - 1,
                         "splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        ICUNIT_ASSERT_EQUAL(ret > 0, 1, ret);
        ret = snprintf_s(path, sizeof(path), sizeof(path) - 1, "/lfsram/bigdir/%s", name);
        ICUNIT_ASSERT_EQUAL(ret > 0, 1, ret);
        fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
        ret = write(fd, "split", strlen("split"));
        ICUNIT_GOTO_EQUAL(ret, (int)strlen("split"), ret, EXIT);
        (void)close(fd);
    }
    for (i = 0; i < LFSRAM_SPLIT_FILES; i += 2) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "/lfsram/bigdir/splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        (void)unlink(path);
    }
    for (i = 0; i < LFSRAM_SPLIT_FILES; i += 4) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "/lfsram/bigdir/splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        fd = open(path, O_CREAT | O_WRONLY, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
        (void)close(fd);
    }

    for (i = 0; i < 3; i++) { /* 3: splitfile005x0..splitfile005x2 */
        ret = snprintf_s(path, sizeof(path), sizeof(path) - 1, "/lfsram/bigdir/splitfile005x%d", i);
        ICUNIT_ASSERT_EQUAL(ret > 0, 1, ret);
        ret = mkdir(path, 0777);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }
    fd = open("/lfsram/bigdir/splitfile005x1/sf", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "subdata", strlen("subdata"));
    ICUNIT_GOTO_EQUAL(ret, (int)strlen("subdata"), ret, EXIT);
    ret = lseek(fd, 0, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 0, LFSRAM_RW_BUF_LEN);
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (int)strlen("subdata"), ret, EXIT);
    ret = strcmp(buf, "subdata");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (void)close(fd);

    dir = opendir("/lfsram/bigdir");
    ICUNIT_GOTO_NOT_EQUAL(dir, NULL, dir, EXIT);
    while ((entry = readdir(dir)) != NULL) {
        if ((strcmp(entry->d_name, ".") == 0) || (strcmp(entry->d_name, "..") == 0)) {
            continue;
        }
        cnt++;
    }
    (void)closedir(dir);
    dir = NULL;
    ICUNIT_GOTO_EQUAL(cnt, 33, cnt, EXIT);

    ret = umount("/lfsram");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat("/lfsram/bigdir/splitfile005x1/sf", &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((int)st.st_size, (int)strlen("subdata"), (int)st.st_size, EXIT);
    cnt = 0;
    dir = opendir("/lfsram/bigdir");
    ICUNIT_GOTO_NOT_EQUAL(dir, NULL, dir, EXIT);
    while ((entry = readdir(dir)) != NULL) {
        if ((strcmp(entry->d_name, ".") == 0) || (strcmp(entry->d_name, "..") == 0)) {
            continue;
        }
        cnt++;
    }
    (void)closedir(dir);
    dir = NULL;
    ICUNIT_GOTO_EQUAL(cnt, 33, cnt, EXIT);

EXIT:
    if (dir != NULL) {
        (void)closedir(dir);
    }
    (void)unlink("/lfsram/bigdir/splitfile005x1/sf");
    for (i = 0; i < 3; i++) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1, "/lfsram/bigdir/splitfile005x%d", i);
        (void)rmdir(path);
    }
    for (i = 0; i < LFSRAM_SPLIT_FILES; i++) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "/lfsram/bigdir/splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        (void)unlink(path);
    }
    (void)rmdir("/lfsram/bigdir");
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamAppendRewrite. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamAppendRewrite, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    int i;
    char *buf = g_lfsRamBuf;
    struct stat st = { 0 };
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    (void)umount("/lfsram2");
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open("/lfsram/appf", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'A', LFSRAM_RW_BUF_LEN);
    for (i = 0; i < 1280; i += LFSRAM_BUF_LEN) { /* 1280B = 2.5*512 */
        int chunk = (1280 - i > LFSRAM_BUF_LEN) ? LFSRAM_BUF_LEN : (1280 - i);
        ret = write(fd, buf, chunk);
        ICUNIT_GOTO_EQUAL(ret, chunk, ret, EXIT);
    }
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open("/lfsram/appf", O_APPEND | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'B', LFSRAM_RW_BUF_LEN);
    ret = write(fd, buf, 512);
    ICUNIT_GOTO_EQUAL(ret, 512, ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat("/lfsram/appf", &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((int)st.st_size, 1280 + 512, (int)st.st_size, EXIT);

    fd = open("/lfsram/appf", O_RDWR);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = lseek(fd, 600, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 600, ret, EXIT);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'C', 100);
    ret = write(fd, buf, 100);
    ICUNIT_GOTO_EQUAL(ret, 100, ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open("/lfsram/appf", O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = read(fd, buf, 1280 + 512);
    ICUNIT_GOTO_EQUAL(ret, 1280 + 512, ret, EXIT);
    ICUNIT_GOTO_EQUAL(buf[0], 'A', buf[0], EXIT);
    ICUNIT_GOTO_EQUAL(buf[599], 'A', buf[599], EXIT);
    ICUNIT_GOTO_EQUAL(buf[600], 'C', buf[600], EXIT);
    ICUNIT_GOTO_EQUAL(buf[699], 'C', buf[699], EXIT);
    ICUNIT_GOTO_EQUAL(buf[700], 'A', buf[700], EXIT);
    ICUNIT_GOTO_EQUAL(buf[1279], 'A', buf[1279], EXIT);
    ICUNIT_GOTO_EQUAL(buf[1280], 'B', buf[1280], EXIT);
    ICUNIT_GOTO_EQUAL(buf[1280 + 511], 'B', buf[1280 + 511], EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = umount("/lfsram");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open("/lfsram/appf", O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = read(fd, buf, 1280 + 512);
    ICUNIT_GOTO_EQUAL(ret, 1280 + 512, ret, EXIT);
    ICUNIT_GOTO_EQUAL(buf[600], 'C', buf[600], EXIT);
    ICUNIT_GOTO_EQUAL(buf[1280], 'B', buf[1280], EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    (void)close(fd);
    (void)unlink("/lfsram/appf");
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

#ifdef LOSCFG_SUPPORT_LITTLEFS
/* @brief Tests TestFsLfsRamMkconsistentGc. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamMkconsistentGc, Function | MediumTest | Level2)
{
    int err;
    int i;
    lfs_file_t file;
    char name[64];
    char rbuf[8];
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    (void)umount("/lfsram2");

    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    err = LfsRamDlSetup(true, LFSRAM_BLOCK_SIZE, LFSRAM_DEV_BLOCKS, LFSRAM_BLOCK_SIZE / 2);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_mkdir(&g_lfsRamDl, "bigdir");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    for (i = 0; i < LFSRAM_SPLIT_FILES; i++) {
        (void)snprintf_s(name, sizeof(name), sizeof(name) - 1,
                         "bigdir/gcfile%03d_pad_pad_pad_pad_pad_pad", i);
        err = lfs_file_open(&g_lfsRamDl, &file, name, LFS_O_WRONLY | LFS_O_CREAT);
        ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
        err = lfs_file_write(&g_lfsRamDl, &file, "gc", 2);
        ICUNIT_GOTO_EQUAL(err, 2, err, EXIT);
        err = lfs_file_close(&g_lfsRamDl, &file);
        ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    }
    for (i = 0; i < LFSRAM_SPLIT_FILES; i += 2) {
        (void)snprintf_s(name, sizeof(name), sizeof(name) - 1,
                         "bigdir/gcfile%03d_pad_pad_pad_pad_pad_pad", i);
        err = lfs_remove(&g_lfsRamDl, name);
        ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    }

    err = lfs_fs_mkconsistent(&g_lfsRamDl);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    err = lfs_fs_gc(&g_lfsRamDl);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    err = lfs_fs_mkconsistent(&g_lfsRamDl);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    err = lfs_fs_gc(&g_lfsRamDl);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);

    (void)snprintf_s(name, sizeof(name), sizeof(name) - 1,
                     "bigdir/gcfile%03d_pad_pad_pad_pad_pad_pad", 1);
    err = lfs_file_open(&g_lfsRamDl, &file, name, LFS_O_RDONLY);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    (void)memset_s(rbuf, sizeof(rbuf), 0, sizeof(rbuf));
    err = lfs_file_read(&g_lfsRamDl, &file, rbuf, sizeof(rbuf));
    ICUNIT_GOTO_EQUAL(err, 2, err, EXIT);
    err = lfs_file_close(&g_lfsRamDl, &file);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);

    err = LfsRamDlTeardown();
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    err = lfs_mount(&g_lfsRamDl, &g_lfsRamDlCfg);
    g_lfsRamDlMounted = (err == 0);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    err = lfs_file_open(&g_lfsRamDl, &file, name, LFS_O_RDONLY);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    (void)memset_s(rbuf, sizeof(rbuf), 0, sizeof(rbuf));
    err = lfs_file_read(&g_lfsRamDl, &file, rbuf, sizeof(rbuf));
    ICUNIT_GOTO_EQUAL(err, 2, err, EXIT);
    err = lfs_file_close(&g_lfsRamDl, &file);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);

EXIT:
    for (i = 0; i < LFSRAM_SPLIT_FILES; i++) {
        (void)snprintf_s(name, sizeof(name), sizeof(name) - 1,
                         "bigdir/gcfile%03d_pad_pad_pad_pad_pad_pad", i);
        (void)lfs_remove(&g_lfsRamDl, name);
    }
    (void)lfs_remove(&g_lfsRamDl, "bigdir");
    (void)LfsRamDlTeardown();
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    return POSIX_FS_NO_ERROR;
}
#endif

/* @brief Tests TestFsLfsRamVerifyFail. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamVerifyFail, Function | MediumTest | Level2)
{
    int ret;
    int fd;
    int i;
    char *buf = g_lfsRamBuf;
    char path[PATH_MAX];
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    (void)umount("/lfsram2");
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mkdir("/lfsram/vf", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    for (i = 0; i < LFSRAM_SPLIT_FILES; i++) {
        ret = snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "/lfsram/vf/splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        ICUNIT_ASSERT_EQUAL(ret > 0, 1, ret);
        fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
        (void)close(fd);
    }
    for (i = 0; i < LFSRAM_SPLIT_FILES; i += 2) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "/lfsram/vf/splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        (void)unlink(path);
    }

    g_lfsRamVerifyFail = 1;
    fd = open("/lfsram/vf/newf", O_CREAT | O_TRUNC | O_WRONLY, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "vf", strlen("vf"));
    ICUNIT_GOTO_EQUAL(ret, (int)strlen("vf"), ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open("/lfsram/bigf", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'A', LFSRAM_RW_BUF_LEN);
    for (i = 0; i < 1280; i += LFSRAM_BUF_LEN) { /* 1280B = 2.5*512 */
        int chunk = (1280 - i > LFSRAM_BUF_LEN) ? LFSRAM_BUF_LEN : (1280 - i);
        ret = write(fd, buf, chunk);
        ICUNIT_GOTO_EQUAL(ret, chunk, ret, EXIT);
    }
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open("/lfsram/bigf", O_APPEND | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'B', LFSRAM_RW_BUF_LEN);
    g_lfsRamVerifyFail = 1;
    ret = write(fd, buf, 512);
    ICUNIT_GOTO_EQUAL(ret, 512, ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open("/lfsram/midf", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'M', LFSRAM_RW_BUF_LEN);
    for (i = 0; i < 1280; i += LFSRAM_BUF_LEN) {
        int chunk = (1280 - i > LFSRAM_BUF_LEN) ? LFSRAM_BUF_LEN : (1280 - i);
        ret = write(fd, buf, chunk);
        ICUNIT_GOTO_EQUAL(ret, chunk, ret, EXIT);
    }
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open("/lfsram/midf", O_RDWR);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = lseek(fd, 600, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 600, ret, EXIT);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'C', 64);
    g_lfsRamVerifyFail = 1;
    ret = write(fd, buf, 64);
    ICUNIT_GOTO_EQUAL(ret, 64, ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    g_lfsRamVerifyFail = 0;
    fd = open("/lfsram/bigf", O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = read(fd, buf, 1280 + 512);
    ICUNIT_GOTO_EQUAL(ret, 1280 + 512, ret, EXIT);
    ICUNIT_GOTO_EQUAL(buf[0], 'A', buf[0], EXIT);
    ICUNIT_GOTO_EQUAL(buf[1279], 'A', buf[1279], EXIT);
    ICUNIT_GOTO_EQUAL(buf[1280], 'B', buf[1280], EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open("/lfsram/midf", O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = read(fd, buf, 1280);
    ICUNIT_GOTO_EQUAL(ret, 1280, ret, EXIT);
    ICUNIT_GOTO_EQUAL(buf[599], 'M', buf[599], EXIT);
    ICUNIT_GOTO_EQUAL(buf[600], 'C', buf[600], EXIT);
    ICUNIT_GOTO_EQUAL(buf[663], 'C', buf[663], EXIT);
    ICUNIT_GOTO_EQUAL(buf[664], 'M', buf[664], EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = umount("/lfsram");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open("/lfsram/vf/newf", O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (int)strlen("vf"), ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    (void)close(fd);
    (void)unlink("/lfsram/vf/newf");
    (void)unlink("/lfsram/bigf");
    (void)unlink("/lfsram/midf");
    for (i = 0; i < LFSRAM_SPLIT_FILES; i++) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "/lfsram/vf/splitfile%03d_pad_pad_pad_pad_pad_pad", i);
        (void)unlink(path);
    }
    (void)rmdir("/lfsram/vf");
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

#ifdef LOSCFG_SUPPORT_LITTLEFS
/* @brief Tests TestFsLfsRamReadFailScan. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamReadFailScan, Function | MediumTest | Level1)
{
    int ret;
    int err;
    int fd;
    int blocks = 0;
    char *buf = g_lfsRamBuf;
    struct stat st = { 0 };
    struct lfs_fsinfo fsinfo = { 0 };
    DIR *dir = NULL;
    struct dirent *dent = NULL;
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    (void)umount("/lfsram2");
    struct PartitionCfg cfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsram/rff", O_CREAT | O_TRUNC | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'F', LFSRAM_RW_BUF_LEN);
    ret = write(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir("/lfsram/rfd", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    err = LfsRamDlSetup(false, LFSRAM_BLOCK_SIZE, LFSRAM_DEV_BLOCKS, 0);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);

    dir = opendir("/lfsram");
    ICUNIT_GOTO_NOT_EQUAL(dir, NULL, dir, EXIT);
    dent = readdir(dir);
    ICUNIT_GOTO_NOT_EQUAL(dent, NULL, dent, EXIT);
    dent = readdir(dir);
    ICUNIT_GOTO_NOT_EQUAL(dent, NULL, dent, EXIT);
    fd = open("/lfsram/rff", O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret, EXIT);
    ret = lseek(fd, 0, SEEK_SET);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    err = lfs_fs_stat(&g_lfsRamDl, &fsinfo);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    err = lfs_fs_traverse(&g_lfsRamDl, LfsRamDlCountCb, &blocks);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    ICUNIT_GOTO_EQUAL(blocks > 0, 1, blocks, EXIT);

    g_lfsRamErrMask = 0x1;
    dent = readdir(dir);
    ICUNIT_GOTO_EQUAL(dent, NULL, dent, EXIT);
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ret = stat("/lfsram/rff", &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ret = mkdir("/lfsram/rfd2", 0777);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    err = lfs_fs_traverse(&g_lfsRamDl, LfsRamDlCountCb, NULL);
    ICUNIT_GOTO_EQUAL(err, LFS_ERR_IO, err, EXIT);
    g_lfsRamErrMask = 0;

    dent = readdir(dir);
    ICUNIT_GOTO_NOT_EQUAL(dent, NULL, dent, EXIT);
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_GOTO_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret, EXIT);
    ret = stat("/lfsram/rff", &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    err = lfs_fs_stat(&g_lfsRamDl, &fsinfo);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    err = lfs_fs_traverse(&g_lfsRamDl, LfsRamDlCountCb, NULL);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);

    err = lfs_fs_traverse(&g_lfsRamDl, LfsRamDlFailCb, NULL);
    ICUNIT_GOTO_EQUAL(err, LFS_ERR_IO, err, EXIT);

EXIT:
    if (dir != NULL) {
        (void)closedir(dir);
    }
    (void)close(fd);
    (void)unlink("/lfsram/rff");
    (void)rmdir("/lfsram/rfd");
    (void)rmdir("/lfsram/rfd2");
    (void)LfsRamDlTeardown();
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRamFullDiskOps. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamFullDiskOps, Function | MediumTest | Level1)
{
    int ret;
    int err;
    int fd;
    int i;
    int full = 0;
    char *buf = g_lfsRamBuf;
    lfs_file_t file;
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    (void)umount("/lfsram2");
    (void)umount("/lfsfull2");
    struct PartitionCfg cfg;

    LfsRamFillBigCfg(&cfg);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    /* Second mount point of the same device, dedicated to the close failure
     * branch: a failed close still returns the mount reference, so it can be
     * unmounted at the end of the test */
    ret = mount(NULL, "/lfsfull2", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open("/lfsfull2/dirty", O_CREAT | O_TRUNC | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "dirty", strlen("dirty"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("dirty"), ret);
    g_lfsRamErrMask = 0x2;
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_lfsRamErrMask = 0;

    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 'D', LFSRAM_RW_BUF_LEN);
    full = 0;
    for (i = 0; i < LFSRAM_EXHAUST_CAP; i++) {
        char name[32];
        ret = snprintf_s(name, sizeof(name), sizeof(name) - 1, "/lfsram/fill%03d", i);
        ICUNIT_GOTO_EQUAL(ret > 0, 1, ret, EXIT);
        fd = open(name, O_CREAT | O_TRUNC | O_WRONLY, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
        ret = write(fd, buf, LFSRAM_RW_BUF_LEN);
        if (ret == -1) {
            (void)close(fd);
            (void)unlink(name);
            full = 1;
            break;
        }
        ICUNIT_GOTO_EQUAL(ret, (int)LFSRAM_RW_BUF_LEN, ret, EXIT);
        ret = close(fd);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }
    ICUNIT_GOTO_EQUAL(full, 1, full, EXIT);

    ret = mkdir("/lfsram/nodir", 0777);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOSPC, errno, EXIT);

    err = LfsRamDlSetup(false, LFSRAM_BIG_BLOCK_SIZE, LFSRAM_BIG_BLOCKS, 0);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    err = lfs_file_open(&g_lfsRamDl, &file, "fill000", LFS_O_WRONLY);
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);
    err = lfs_file_truncate(&g_lfsRamDl, &file, 8192);
    ICUNIT_GOTO_EQUAL(err, LFS_ERR_NOSPC, err, EXIT);
    (void)lfs_file_close(&g_lfsRamDl, &file);
    err = LfsRamDlTeardown();
    ICUNIT_GOTO_EQUAL(err, 0, err, EXIT);

    g_lfsRamErrMask = 0x2;
    ret = unlink("/lfsram/fill000");
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    g_lfsRamErrMask = 0;
    ret = unlink("/lfsram/fill000");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = unlink("/lfsram/fill001");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir("/lfsram/okdir", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    (void)close(fd);
    for (i = 0; i < LFSRAM_EXHAUST_CAP; i++) {
        char name[32];
        (void)snprintf_s(name, sizeof(name), sizeof(name) - 1, "/lfsram/fill%03d", i);
        (void)unlink(name);
    }
    (void)unlink("/lfsfull2/dirty");
    (void)rmdir("/lfsram/okdir");
    (void)rmdir("/lfsram/nodir");
    (void)LfsRamDlTeardown();
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/lfsfull2");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}
#endif

/* @brief Tests TestFsLfsRamMountCfgMismatch. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamMountCfgMismatch, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char *buf = g_lfsRamBuf;
    struct stat st = { 0 };
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsro");
    (void)umount("/lfsram2");
    struct PartitionCfg cfg;
    struct PartitionCfg badCfg;

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsram/oldf", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "old", strlen("old"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("old"), ret);
    (void)close(fd);
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    LfsRamFillCfg(&badCfg, 0, LFSRAM_DEV_BLOCKS / 2);
    badCfg.blockSize = LFSRAM_BLOCK_SIZE * 2;
    badCfg.readSize = LFSRAM_BIG_IO_SIZE;
    badCfg.writeSize = LFSRAM_BIG_IO_SIZE;
    badCfg.cacheSize = LFSRAM_BIG_IO_SIZE;
    ret = mount(NULL, "/lfsram2", "littlefs", 0, &badCfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open("/lfsram2/newf", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "newgeo", strlen("newgeo"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("newgeo"), ret);
    ret = lseek(fd, 0, SEEK_SET);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 0, LFSRAM_RW_BUF_LEN);
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("newgeo"), ret);
    ret = strcmp(buf, "newgeo");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = stat("/lfsram2/oldf", &st);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = umount("/lfsram2");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = mount(NULL, "/lfsram2", "littlefs", 0, &badCfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsram2/newf", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 0, LFSRAM_RW_BUF_LEN);
    ret = read(fd, buf, LFSRAM_RW_BUF_LEN);
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("newgeo"), ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (void)unlink("/lfsram2/newf");
    ret = umount("/lfsram2");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_LFSRAM_TWO_BACKENDS
 * @tc.name     LfsRamTwoBackends
 * @tc.desc     Mount two littlefs volumes with different block backends and
 *              verify that each keeps its own backend and data
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamTwoBackends, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char *buf = g_lfsRamBuf;
    struct PartitionCfg cfgA;
    struct PartitionCfg cfgB;
    static const char payloadA[] = "backend-A";
    static const char payloadB[] = "backend-B";

    /* Clear leftover error injection and mounts */
    g_lfsRamErrMask = 0;
    g_lfsRamVerifyFail = 0;
    (void)umount("/lfsram");
    (void)umount("/lfsram2");

    if (g_lfsRamDev2 == NULL) {
        return POSIX_FS_NO_ERROR; /* skip when the second disk is unavailable */
    }

    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));
    (void)memset_s(g_lfsRamDev2, ((UINT32)LFSRAM2_DEV_SIZE), 0, ((UINT32)LFSRAM2_DEV_SIZE));
    LfsRamFillCfg(&cfgA, 0, LFSRAM_DEV_BLOCKS);
    LfsRamFillCfg2(&cfgB, 0, LFSRAM2_DEV_BLOCKS);

    /* Mount backend A and write data */
    ret = mount(NULL, "/lfsram", "littlefs", 0, &cfgA);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsram/a.txt", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, payloadA, sizeof(payloadA) - 1);
    ICUNIT_ASSERT_EQUAL(ret, (int)(sizeof(payloadA) - 1), ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    /* Mount backend B: A's later I/O must not follow B's backend */
    ret = mount(NULL, "/lfsram2", "littlefs", 0, &cfgB);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsram2/b.txt", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, payloadB, sizeof(payloadB) - 1);
    ICUNIT_ASSERT_EQUAL(ret, (int)(sizeof(payloadB) - 1), ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    /* Each volume must read back its own data */
    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 0, LFSRAM_RW_BUF_LEN);
    fd = open("/lfsram/a.txt", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = read(fd, buf, sizeof(payloadA) - 1);
    ICUNIT_ASSERT_EQUAL(ret, (int)(sizeof(payloadA) - 1), ret);
    ICUNIT_ASSERT_EQUAL(strncmp(buf, payloadA, sizeof(payloadA) - 1), 0, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (void)memset_s(buf, LFSRAM_RW_BUF_LEN, 0, LFSRAM_RW_BUF_LEN);
    fd = open("/lfsram2/b.txt", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = read(fd, buf, sizeof(payloadB) - 1);
    ICUNIT_ASSERT_EQUAL(ret, (int)(sizeof(payloadB) - 1), ret);
    ICUNIT_ASSERT_EQUAL(strncmp(buf, payloadB, sizeof(payloadB) - 1), 0, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (void)unlink("/lfsram/a.txt");
    (void)unlink("/lfsram2/b.txt");
    ret = umount("/lfsram");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/lfsram2");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_LFSRAM_EXPLICIT_DEV_MOUNT
 * @tc.name     LfsRamExplicitDevMount
 * @tc.desc     An explicit mount source selects the named device, and a later
 *              mount(NULL, ...) on the same mount point reuses that binding
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamExplicitDevMount, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    int lengthArray[1] = { LFSRAM_DEV_SIZE }; /* 1: single partition */
    int addrArray[1] = { 0 };                 /* 1: single partition */
    char buf[8] = { 0 };                      /* 8: read-back buffer */
    struct PartitionCfg cfg;

    /* Clear leftover error injection and mounts */
    g_lfsRamErrMask = 0;
    (void)umount("/lfsname");

    /* flash9 is registered by TestFsLfsRamDiskPartition; EEXIST is tolerated so
     * the case can be re-entered across rounds */
    ret = LOS_DiskPartition("flash9", "littlefs", lengthArray, addrArray, 1);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, -EEXIST, errno);
    }

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);
    (void)memset_s(g_lfsRamDev, ((UINT32)LFSRAM_DEV_SIZE), 0, ((UINT32)LFSRAM_DEV_SIZE));

    /* Explicit source name: takes the name-match path of the device resolution,
     * which every other littlefs case (mount(NULL, ...)) does not cover */
    ret = mount("flash9", "/lfsname", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsname/namefile", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "name", 4); /* 4: payload length */
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/lfsname");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    /* Remount the same path without a source: it must reuse the binding the
     * explicit mount just established, so the data written above is still there */
    ret = mount(NULL, "/lfsname", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/lfsname/namefile", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = read(fd, buf, 4); /* 4: payload length */
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ICUNIT_ASSERT_EQUAL(strncmp(buf, "name", 4), 0, buf[0]);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/lfsname");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_LFSRAM_BAD_DEV_NAME
 * @tc.name     LfsRamBadDevName
 * @tc.desc     An explicit mount source naming no registered device fails with
 *              ENODEV instead of silently mounting another disk
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRamBadDevName, Function | MediumTest | Level1)
{
    int ret;
    struct PartitionCfg cfg;

    /* Clear leftover error injection and mounts */
    g_lfsRamErrMask = 0;
    (void)umount("/lfsbad");

    LfsRamFillCfg(&cfg, 0, LFSRAM_DEV_BLOCKS);

    /* "flash9p01" is not registered: a mistyped source must not fall back to
     * another disk (which would then be mounted and possibly formatted) */
    ret = mount("flash9p01", "/lfsbad", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENODEV, errno);

    /* The failed mount must leave no mount point behind: a NULL-source mount of
     * the same path is accepted, not rejected as EBUSY */
    ret = mount(NULL, "/lfsbad", "littlefs", 0, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/lfsbad");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

void PosixFsLfsRamTest(void)
{
    g_lfsRamDev = (UINT8 *)LOS_MemAlloc(LOSCFG_SYS_HEAP_ADDR, LFSRAM_DEV_SIZE);
    g_lfsRamBuf = (char *)LOS_MemAlloc(LOSCFG_SYS_HEAP_ADDR, LFSRAM_RW_BUF_LEN);
    /* Missing second disk only skips this case */
    g_lfsRamDev2 = (UINT8 *)LOS_MemAlloc(LOSCFG_SYS_HEAP_ADDR, LFSRAM2_DEV_SIZE);
    if (g_lfsRamDev == NULL || g_lfsRamBuf == NULL) {
        dprintf("PosixFsLfsRamTest: alloc dev/buf failed, skip\n");
        (void)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, g_lfsRamDev);
        (void)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, g_lfsRamBuf);
        (void)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, g_lfsRamDev2);
        g_lfsRamDev = NULL;
        g_lfsRamBuf = NULL;
        g_lfsRamDev2 = NULL;
        return;
    }

#if !defined(CHIP_HI3322)
    RUN_ONE_TESTCASE_M(TestFsLfsRamUmountRoot, TEST_FN_FS_VFS);
#endif
#if defined(CHIP_HI3322)
    /* Isolated: a normal case that must be enabled manually to verify. */
    TEST_CASE_ISOLATE(RUN_ONE_TESTCASE_M(TestFsLfsRamUmountRoot, TEST_FN_FS_VFS));
#endif
    RUN_ONE_TESTCASE_M(TestFsLfsRamDiskPartition, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamMountFormatFallback, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamMountCorrupt, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamMountFail, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamExhaustion, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamDirSplit, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamRelocate, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamWriteFail, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamFormatOps, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamRdonlyMount, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamRenameCrossDir, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamMkdirInSplitDir, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamAppendRewrite, TEST_FN_FS_VFS);
#ifdef LOSCFG_SUPPORT_LITTLEFS
    RUN_ONE_TESTCASE_M(TestFsLfsRamMkconsistentGc, TEST_FN_FS_VFS);
#endif
    RUN_ONE_TESTCASE_M(TestFsLfsRamVerifyFail, TEST_FN_FS_VFS);
#ifdef LOSCFG_SUPPORT_LITTLEFS
    RUN_ONE_TESTCASE_M(TestFsLfsRamReadFailScan, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRamFullDiskOps, TEST_FN_FS_VFS);
#endif
    RUN_ONE_TESTCASE_M(TestFsLfsRamMountCfgMismatch, TEST_FN_FS_VFS);
    /* Two littlefs volumes mounted at the same time: every mount point keeps
     * its own block context, so no volume can hijack another one's block I/O
     * (multi-volume regression coverage). */
    RUN_ONE_TESTCASE_M(TestFsLfsRamTwoBackends, TEST_FN_FS_VFS);
    /* Explicit-name mount: the only case covering the name-match branch of the
     * device resolution; every other littlefs case mounts with a NULL source */
    RUN_ONE_TESTCASE_M(TestFsLfsRamExplicitDevMount, TEST_FN_FS_VFS);
#ifdef LOSCFG_SUPPORT_LITTLEFS
    /* Failure mode of an explicit source, independent of the multi-volume fix */
    RUN_ONE_TESTCASE_M(TestFsLfsRamBadDevName, TEST_FN_FS_VFS);
#endif

    (void)umount("/lfsram");
    (void)umount("/lfsro");
    (void)umount("/lfsram2");
    (void)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, g_lfsRamDev);
    (void)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, g_lfsRamBuf);
    (void)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, g_lfsRamDev2);
    g_lfsRamDev = NULL;
    g_lfsRamBuf = NULL;
    g_lfsRamDev2 = NULL;
}
