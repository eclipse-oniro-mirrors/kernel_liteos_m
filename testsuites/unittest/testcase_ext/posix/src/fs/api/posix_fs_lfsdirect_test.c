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
#include "los_memory.h"
#ifdef LOSCFG_SUPPORT_LITTLEFS
#include "lfs.h"
#include "lfs_rambd.h"

#define DIRECT_ERASE_SIZE       512
#define DIRECT_MAX_BLOCKS       64
#define DIRECT_BLOCKS           32
#define DIRECT_IO_SIZE          64
#define DIRECT_BUF_LEN          1024
#define DIRECT_FILE_NUM         5

static uint8_t *g_directRambdBuf = NULL;
static struct lfs_rambd_config g_directBdCfg;
static lfs_rambd_t g_directRambd;
static struct lfs_config g_directCfg;
static lfs_t g_directLfs;

static int LfsDirectSetup(bool format, lfs_size_t blockCount)
{
    int err;

    (void)memset_s(&g_directBdCfg, sizeof(g_directBdCfg), 0, sizeof(g_directBdCfg));
    g_directBdCfg.read_size = DIRECT_IO_SIZE;
    g_directBdCfg.prog_size = DIRECT_IO_SIZE;
    g_directBdCfg.erase_size = DIRECT_ERASE_SIZE;
    g_directBdCfg.erase_count = blockCount;
    g_directBdCfg.buffer = g_directRambdBuf;

    (void)memset_s(&g_directCfg, sizeof(g_directCfg), 0, sizeof(g_directCfg));
    g_directCfg.context = &g_directRambd;
    g_directCfg.read = lfs_rambd_read;
    g_directCfg.prog = lfs_rambd_prog;
    g_directCfg.erase = lfs_rambd_erase;
    g_directCfg.sync = lfs_rambd_sync;
    g_directCfg.read_size = DIRECT_IO_SIZE;
    g_directCfg.prog_size = DIRECT_IO_SIZE;
    g_directCfg.block_size = DIRECT_ERASE_SIZE;
    g_directCfg.block_count = blockCount;
    g_directCfg.cache_size = DIRECT_IO_SIZE;
    g_directCfg.lookahead_size = 8;
    g_directCfg.block_cycles = 500;

    err = lfs_rambd_create(&g_directCfg, &g_directBdCfg);
    if (err != 0) {
        return err;
    }
    if (format) {
        err = lfs_format(&g_directLfs, &g_directCfg);
        if (err != 0) {
            return err;
        }
    }
    return lfs_mount(&g_directLfs, &g_directCfg);
}

static void LfsDirectTeardown(void)
{
    (void)lfs_unmount(&g_directLfs);
    (void)lfs_rambd_destroy(&g_directCfg);
}

/* @brief Tests TestFsLfsDirectTruncate. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectTruncate, Function | MediumTest | Level1)
{
    int err;
    lfs_file_t file;
    char buf[DIRECT_BUF_LEN];

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "tf", LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    (void)memset_s(buf, sizeof(buf), 'T', sizeof(buf));
    for (int i = 0; i < 600; i += DIRECT_BUF_LEN) {
        lfs_size_t chunk = (600 - i > DIRECT_BUF_LEN) ? DIRECT_BUF_LEN : (600 - i);
        err = lfs_file_write(&g_directLfs, &file, buf, chunk);
        ICUNIT_ASSERT_EQUAL(err, (int)chunk, err);
    }
    err = lfs_file_truncate(&g_directLfs, &file, 300);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "tf", LFS_O_WRONLY);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_truncate(&g_directLfs, &file, 10);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "tf", LFS_O_RDONLY);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL((int)lfs_file_size(&g_directLfs, &file), 10, -1);
    err = lfs_file_read(&g_directLfs, &file, buf, 10);
    ICUNIT_ASSERT_EQUAL(err, 10, err);
    ICUNIT_ASSERT_EQUAL(buf[0], 'T', buf[0]);

    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_open(&g_directLfs, &file, "tf", LFS_O_WRONLY);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_truncate(&g_directLfs, &file, 100);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_open(&g_directLfs, &file, "tf", LFS_O_RDONLY);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_read(&g_directLfs, &file, buf, 100);
    ICUNIT_ASSERT_EQUAL(err, 100, err);
    ICUNIT_ASSERT_EQUAL(buf[0], 'T', buf[0]);
    ICUNIT_ASSERT_EQUAL(buf[10], 0, buf[10]);
    ICUNIT_ASSERT_EQUAL(buf[99], 0, buf[99]);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "tf", LFS_O_WRONLY);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_truncate(&g_directLfs, &file, (lfs_off_t)LFS_FILE_MAX + 1);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_INVAL, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_remove(&g_directLfs, "tf");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectFilePos. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectFilePos, Function | MediumTest | Level1)
{
    int err;
    lfs_file_t file;
    char buf[DIRECT_BUF_LEN];
    const char *msg = "kittycatcat";

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "pf", LFS_O_WRONLY | LFS_O_CREAT | LFS_O_APPEND);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    for (int i = 0; i < 132; i++) {
        err = lfs_file_write(&g_directLfs, &file, msg, strlen(msg));
        ICUNIT_ASSERT_EQUAL(err, (int)strlen(msg), err);
        if (i == 0) {
            ICUNIT_ASSERT_EQUAL((int)lfs_file_tell(&g_directLfs, &file), (int)strlen(msg), -1);
        }
    }
    ICUNIT_ASSERT_EQUAL((int)lfs_file_tell(&g_directLfs, &file), 132 * (int)strlen(msg), -1);
    ICUNIT_ASSERT_EQUAL((int)lfs_file_size(&g_directLfs, &file), 132 * (int)strlen(msg), -1);

    err = lfs_file_rewind(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL((int)lfs_file_tell(&g_directLfs, &file), 0, -1);
    ICUNIT_ASSERT_EQUAL((int)lfs_file_size(&g_directLfs, &file), 132 * (int)strlen(msg), -1);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "pf", LFS_O_RDONLY);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = (int)lfs_file_seek(&g_directLfs, &file, 100, LFS_SEEK_SET);
    ICUNIT_ASSERT_EQUAL(err, 100, err);
    ICUNIT_ASSERT_EQUAL((int)lfs_file_tell(&g_directLfs, &file), 100, -1);
    err = (int)lfs_file_seek(&g_directLfs, &file, -(lfs_soff_t)strlen(msg), LFS_SEEK_CUR);
    ICUNIT_ASSERT_EQUAL(err, 100 - (int)strlen(msg), err);
    err = (int)lfs_file_seek(&g_directLfs, &file, -(lfs_soff_t)strlen(msg), LFS_SEEK_END);
    ICUNIT_ASSERT_EQUAL(err, 132 * (int)strlen(msg) - (int)strlen(msg), err);
    err = lfs_file_read(&g_directLfs, &file, buf, strlen(msg));
    ICUNIT_ASSERT_EQUAL(err, (int)strlen(msg), err);
    err = memcmp(buf, msg, strlen(msg));
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = (int)lfs_file_seek(&g_directLfs, &file, -1, LFS_SEEK_SET);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_INVAL, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_remove(&g_directLfs, "pf");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectOpenCfg. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectOpenCfg, Function | MediumTest | Level1)
{
    int err;
    lfs_file_t file;
    static uint8_t fileBuf[DIRECT_IO_SIZE];
    struct lfs_file_config fcfg = {0};
    const char *msg = "Hello World!";

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    fcfg.buffer = fileBuf;
    fcfg.attrs = NULL;
    fcfg.attr_count = 0;
    err = lfs_file_opencfg(&g_directLfs, &file, "cf", LFS_O_WRONLY | LFS_O_CREAT | LFS_O_EXCL, &fcfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_write(&g_directLfs, &file, msg, strlen(msg) + 1);
    ICUNIT_ASSERT_EQUAL(err, (int)strlen(msg) + 1, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    struct lfs_file_config defcfg = {0};
    err = lfs_file_opencfg(&g_directLfs, &file, "cf", LFS_O_RDONLY, &defcfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    char buf[32];
    err = lfs_file_read(&g_directLfs, &file, buf, strlen(msg) + 1);
    ICUNIT_ASSERT_EQUAL(err, (int)strlen(msg) + 1, err);
    err = strcmp(buf, msg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_opencfg(&g_directLfs, &file, "cf", LFS_O_WRONLY | LFS_O_CREAT | LFS_O_EXCL, &fcfg);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_EXIST, err);

    err = lfs_remove(&g_directLfs, "cf");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectDirPos. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectDirPos, Function | MediumTest | Level1)
{
    int err;
    int i;
    lfs_file_t file;
    lfs_dir_t dir;
    struct lfs_info info;
    char name[32];
    char nameAt3[32];
    lfs_off_t tellAt3 = 0;

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_mkdir(&g_directLfs, "dp");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    for (i = 0; i < DIRECT_FILE_NUM; i++) {
        (void)snprintf_s(name, sizeof(name), sizeof(name) - 1, "dp/f%d", i);
        err = lfs_file_open(&g_directLfs, &file, name, LFS_O_WRONLY | LFS_O_CREAT);
        ICUNIT_ASSERT_EQUAL(err, 0, err);
        err = lfs_file_close(&g_directLfs, &file);
        ICUNIT_ASSERT_EQUAL(err, 0, err);
    }

    err = lfs_dir_open(&g_directLfs, &dir, "dp");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    for (i = 0; i < 3; i++) {
        err = lfs_dir_read(&g_directLfs, &dir, &info);
        ICUNIT_ASSERT_EQUAL(err, 1, err);
    }
    err = lfs_dir_read(&g_directLfs, &dir, &info);
    ICUNIT_ASSERT_EQUAL(err, 1, err);
    tellAt3 = lfs_dir_tell(&g_directLfs, &dir);
    ICUNIT_ASSERT_NOT_EQUAL((int)tellAt3, 0, -1);
    err = lfs_dir_read(&g_directLfs, &dir, &info);
    ICUNIT_ASSERT_EQUAL(err, 1, err);
    (void)strcpy_s(nameAt3, sizeof(nameAt3), info.name);

    while ((err = lfs_dir_read(&g_directLfs, &dir, &info)) == 1) {
    }
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_dir_seek(&g_directLfs, &dir, tellAt3);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_dir_read(&g_directLfs, &dir, &info);
    ICUNIT_ASSERT_EQUAL(err, 1, err);
    err = strcmp(info.name, nameAt3);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_dir_rewind(&g_directLfs, &dir);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL((int)lfs_dir_tell(&g_directLfs, &dir), 0, -1);
    err = lfs_dir_read(&g_directLfs, &dir, &info);
    ICUNIT_ASSERT_EQUAL(err, 1, err);
    err = strcmp(info.name, ".");
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_dir_seek(&g_directLfs, &dir, 9999);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_INVAL, err);

    err = lfs_dir_close(&g_directLfs, &dir);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    for (i = 0; i < DIRECT_FILE_NUM; i++) {
        (void)snprintf_s(name, sizeof(name), sizeof(name) - 1, "dp/f%d", i);
        (void)lfs_remove(&g_directLfs, name);
    }
    err = lfs_remove(&g_directLfs, "dp");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectAttrs. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectAttrs, Function | MediumTest | Level1)
{
    int err;
    lfs_file_t file;
    char buf[64];

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "af", LFS_O_WRONLY | LFS_O_CREAT);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_setattr(&g_directLfs, "af", 0x01, "data", 4);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_getattr(&g_directLfs, "af", 0x01, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(err, 4, err);
    err = memcmp(buf, "data", 4);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_setattr(&g_directLfs, "af", 0x01, "new", 3);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_getattr(&g_directLfs, "af", 0x01, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(err, 3, err);
    err = lfs_setattr(&g_directLfs, "af", 0x02, "second", 6);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_getattr(&g_directLfs, "af", 0x02, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(err, 6, err);
    err = lfs_getattr(&g_directLfs, "af", 0x77, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_NOATTR, err);
    err = lfs_removeattr(&g_directLfs, "af", 0x01);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_getattr(&g_directLfs, "af", 0x01, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_NOATTR, err);
    err = lfs_removeattr(&g_directLfs, "af", 0x01);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_setattr(&g_directLfs, "no_such", 0x01, "x", 1);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_NOENT, err);
    err = lfs_getattr(&g_directLfs, "no_such", 0x01, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_NOENT, err);
    static char bigAttr[LFS_ATTR_MAX + 2];
    err = lfs_setattr(&g_directLfs, "af", 0x03, bigAttr, sizeof(bigAttr));
    ICUNIT_ASSERT_EQUAL(err < 0, 1, err);

    err = lfs_remove(&g_directLfs, "af");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectFsStat. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectFsStat, Function | MediumTest | Level1)
{
    int err;
    struct lfs_fsinfo fsinfo = {0};

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_fs_stat(&g_directLfs, &fsinfo);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL((int)fsinfo.disk_version, (int)LFS_DISK_VERSION, (int)fsinfo.disk_version);
    ICUNIT_ASSERT_EQUAL((int)fsinfo.block_size, DIRECT_ERASE_SIZE, (int)fsinfo.block_size);
    ICUNIT_ASSERT_EQUAL((int)fsinfo.block_count, DIRECT_BLOCKS, (int)fsinfo.block_count);
    ICUNIT_ASSERT_EQUAL((int)fsinfo.name_max, LFS_NAME_MAX, (int)fsinfo.name_max);
    ICUNIT_ASSERT_EQUAL((int)fsinfo.file_max, LFS_FILE_MAX, (int)fsinfo.file_max);
    ICUNIT_ASSERT_EQUAL((int)fsinfo.attr_max, LFS_ATTR_MAX, (int)fsinfo.attr_max);

    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

static int LfsDirectTraverseCb(void *data, lfs_block_t block)
{
    uint8_t *seen = (uint8_t *)data;
    seen[block / 8] |= (uint8_t)(1 << (block % 8));
    return 0;
}

/* @brief Tests TestFsLfsDirectFsSizeTraverse. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectFsSizeTraverse, Function | MediumTest | Level1)
{
    int err;
    int i;
    int cnt = 0;
    lfs_file_t file;
    lfs_ssize_t size0;
    lfs_ssize_t size1;
    static uint8_t seen[DIRECT_MAX_BLOCKS / 8];
    char buf[DIRECT_BUF_LEN];

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    size0 = lfs_fs_size(&g_directLfs);
    ICUNIT_ASSERT_NOT_EQUAL((int)size0, 0, -1);
    ICUNIT_ASSERT_EQUAL((int)(size0 > 0 && size0 <= DIRECT_BLOCKS), 1, (int)size0);

    (void)memset_s(buf, sizeof(buf), 'S', sizeof(buf));
    err = lfs_file_open(&g_directLfs, &file, "szf", LFS_O_WRONLY | LFS_O_CREAT);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    for (i = 0; i < 6; i++) { /* 6KB = 6*1024 */
        err = lfs_file_write(&g_directLfs, &file, buf, DIRECT_BUF_LEN);
        ICUNIT_ASSERT_EQUAL(err, DIRECT_BUF_LEN, err);
    }
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    size1 = lfs_fs_size(&g_directLfs);
    ICUNIT_ASSERT_EQUAL((int)(size1 > size0), 1, (int)(size1 - size0));

    (void)memset_s(seen, sizeof(seen), 0, sizeof(seen));
    err = lfs_fs_traverse(&g_directLfs, LfsDirectTraverseCb, seen);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    for (i = 0; i < DIRECT_BLOCKS; i++) {
        if (seen[i / 8] & (1 << (i % 8))) {
            cnt++;
        }
    }
    ICUNIT_ASSERT_EQUAL(cnt, (int)size1, cnt);

    err = lfs_remove(&g_directLfs, "szf");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectFsGrow. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectFsGrow, Function | MediumTest | Level1)
{
    int err;
    lfs_file_t file;
    lfs_ssize_t sz;
    struct lfs_fsinfo fsinfo = {0};
    static char big[DIRECT_BUF_LEN];

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_fs_grow(&g_directLfs, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_fs_grow(&g_directLfs, DIRECT_MAX_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_fs_stat(&g_directLfs, &fsinfo);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL((int)fsinfo.block_count, DIRECT_MAX_BLOCKS, (int)fsinfo.block_count);

    (void)memset_s(big, sizeof(big), 'G', sizeof(big));
    err = lfs_file_open(&g_directLfs, &file, "growf", LFS_O_WRONLY | LFS_O_CREAT);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    for (int i = 0; i < 20; i++) {
        err = lfs_file_write(&g_directLfs, &file, big, sizeof(big));
        ICUNIT_ASSERT_EQUAL(err, (int)sizeof(big), err);
    }
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_unmount(&g_directLfs);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    g_directCfg.block_count = DIRECT_MAX_BLOCKS;
    err = lfs_mount(&g_directLfs, &g_directCfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_open(&g_directLfs, &file, "growf", LFS_O_RDONLY);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL((int)lfs_file_size(&g_directLfs, &file), 20 * 1024, -1);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    sz = lfs_fs_size(&g_directLfs);
    ICUNIT_ASSERT_EQUAL((int)(sz > DIRECT_BLOCKS), 1, (int)sz);

    (void)lfs_remove(&g_directLfs, "growf");
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectFsGcMkconsistent. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectFsGcMkconsistent, Function | MediumTest | Level1)
{
    int err;
    lfs_file_t file;

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_fs_mkconsistent(&g_directLfs);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_fs_gc(&g_directLfs);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    for (int i = 0; i < 4; i++) {
        char name[16];
        (void)snprintf_s(name, sizeof(name), sizeof(name) - 1, "gf%d", i);
        err = lfs_file_open(&g_directLfs, &file, name, LFS_O_WRONLY | LFS_O_CREAT);
        ICUNIT_ASSERT_EQUAL(err, 0, err);
        err = lfs_file_write(&g_directLfs, &file, "gc", 2);
        ICUNIT_ASSERT_EQUAL(err, 2, err);
        err = lfs_file_close(&g_directLfs, &file);
        ICUNIT_ASSERT_EQUAL(err, 0, err);
    }
    err = lfs_fs_mkconsistent(&g_directLfs);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_fs_gc(&g_directLfs);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "gf0", LFS_O_RDONLY);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    for (int i = 0; i < 4; i++) {
        char name[16];
        (void)snprintf_s(name, sizeof(name), sizeof(name) - 1, "gf%d", i);
        (void)lfs_remove(&g_directLfs, name);
    }
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectRambd. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectRambd, Function | MediumTest | Level1)
{
    int err;
    struct lfs_rambd_config bdCfg = {0};
    struct lfs_config cfg = {0};
    lfs_rambd_t rambd;
    uint8_t wBuf[DIRECT_IO_SIZE];
    uint8_t rBuf[DIRECT_IO_SIZE];

    bdCfg.read_size = DIRECT_IO_SIZE;
    bdCfg.prog_size = DIRECT_IO_SIZE;
    bdCfg.erase_size = DIRECT_ERASE_SIZE;
    bdCfg.erase_count = 2;
    bdCfg.buffer = NULL;

    (void)memset_s(&cfg, sizeof(cfg), 0, sizeof(cfg));
    cfg.context = &rambd;
    cfg.read = lfs_rambd_read;
    cfg.prog = lfs_rambd_prog;
    cfg.erase = lfs_rambd_erase;
    cfg.sync = lfs_rambd_sync;
    cfg.read_size = DIRECT_IO_SIZE;
    cfg.prog_size = DIRECT_IO_SIZE;
    cfg.block_size = DIRECT_ERASE_SIZE;
    cfg.block_count = 2;

    err = lfs_rambd_create(&cfg, &bdCfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    (void)memset_s(wBuf, sizeof(wBuf), 0xA5, sizeof(wBuf));
    err = lfs_rambd_prog(&cfg, 1, 0, wBuf, sizeof(wBuf));
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_rambd_read(&cfg, 1, 0, rBuf, sizeof(rBuf));
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = memcmp(rBuf, wBuf, sizeof(wBuf));
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_rambd_erase(&cfg, 1);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_rambd_read(&cfg, 1, 0, rBuf, sizeof(rBuf));
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL(rBuf[0], 0xA5, rBuf[0]);
    err = lfs_rambd_sync(&cfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_rambd_destroy(&cfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectSuperblockCfg. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectSuperblockCfg, Function | MediumTest | Level1)
{
    int err;
    lfs_file_t file;
    char buf[DIRECT_BUF_LEN];
    static uint8_t readBuf[DIRECT_IO_SIZE];
    static uint8_t progBuf[DIRECT_IO_SIZE];
    static uint8_t lookBuf[8];

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_unmount(&g_directLfs);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    g_directCfg.name_max = 100;
    err = lfs_mount(&g_directLfs, &g_directCfg);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_INVAL, err);
    g_directCfg.name_max = 0;
    g_directCfg.file_max = 100;
    err = lfs_mount(&g_directLfs, &g_directCfg);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_INVAL, err);
    g_directCfg.file_max = 0;
    g_directCfg.attr_max = 100;
    err = lfs_mount(&g_directLfs, &g_directCfg);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_INVAL, err);
    g_directCfg.attr_max = 0;

#ifdef LFS_MULTIVERSION
    struct lfs_fsinfo fsinfo = { 0 };
    g_directCfg.disk_version = 0x00020000;
    err = lfs_format(&g_directLfs, &g_directCfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    g_directCfg.disk_version = 0;
    err = lfs_mount(&g_directLfs, &g_directCfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_fs_stat(&g_directLfs, &fsinfo);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL((int)fsinfo.disk_version, 0x00020000, (int)fsinfo.disk_version);
    err = lfs_mkdir(&g_directLfs, "vdir");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_fs_stat(&g_directLfs, &fsinfo);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL((int)fsinfo.disk_version, (int)LFS_DISK_VERSION, (int)fsinfo.disk_version);
    (void)lfs_remove(&g_directLfs, "vdir");
    err = lfs_unmount(&g_directLfs);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
#endif

    g_directCfg.read_buffer = readBuf;
    g_directCfg.prog_buffer = progBuf;
    g_directCfg.lookahead_buffer = lookBuf;
    err = lfs_mount(&g_directLfs, &g_directCfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "sbf", LFS_O_WRONLY | LFS_O_CREAT);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_write(&g_directLfs, &file, "Hello", strlen("Hello") + 1);
    ICUNIT_ASSERT_EQUAL(err, (int)strlen("Hello") + 1, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_open(&g_directLfs, &file, "sbf", LFS_O_RDONLY);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    (void)memset_s(buf, sizeof(buf), 0, sizeof(buf));
    err = lfs_file_read(&g_directLfs, &file, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(err, (int)strlen("Hello") + 1, err);
    err = strcmp(buf, "Hello");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_remove(&g_directLfs, "sbf");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsDirectOpenCfgAttrs. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsDirectOpenCfgAttrs, Function | MediumTest | Level1)
{
    int err;
    lfs_file_t file;
    char rBuf0[8] = { 0 };
    char rBuf1[8] = { 0 };
    char buf[DIRECT_BUF_LEN];
    static char attrData[] = "newattr";
    static char bigAttr[LFS_ATTR_MAX + 2];
    static char longName[LFS_NAME_MAX + 2];
    struct lfs_attr rAttrs[2];
    struct lfs_attr wAttrs[1];
    struct lfs_attr overAttrs[1];
    struct lfs_file_config fcfg = { 0 };

    err = LfsDirectSetup(true, DIRECT_BLOCKS);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    err = lfs_file_open(&g_directLfs, &file, "af", LFS_O_WRONLY | LFS_O_CREAT);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_setattr(&g_directLfs, "af", 0x11, "attr", 4);
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    rAttrs[0].type = 0x11;
    rAttrs[0].buffer = rBuf0;
    rAttrs[0].size = 4;
    rAttrs[1].type = 0x22;
    rAttrs[1].buffer = rBuf1;
    rAttrs[1].size = 4;
    fcfg.attrs = rAttrs;
    fcfg.attr_count = 2;
    err = lfs_file_opencfg(&g_directLfs, &file, "af", LFS_O_RDONLY, &fcfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = memcmp(rBuf0, "attr", 4);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    ICUNIT_ASSERT_EQUAL(rBuf1[0], 0, rBuf1[0]);

    wAttrs[0].type = 0x33;
    wAttrs[0].buffer = attrData;
    wAttrs[0].size = strlen(attrData);
    fcfg.attrs = wAttrs;
    fcfg.attr_count = 1;
    err = lfs_file_opencfg(&g_directLfs, &file, "af", LFS_O_WRONLY, &fcfg);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_file_write(&g_directLfs, &file, "data", 4);
    ICUNIT_ASSERT_EQUAL(err, 4, err);
    err = lfs_file_close(&g_directLfs, &file);
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    err = lfs_getattr(&g_directLfs, "af", 0x33, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(err, (int)strlen(attrData), err);
    err = memcmp(buf, attrData, strlen(attrData));
    ICUNIT_ASSERT_EQUAL(err, 0, err);

    overAttrs[0].type = 0x44;
    overAttrs[0].buffer = bigAttr;
    overAttrs[0].size = sizeof(bigAttr);
    fcfg.attrs = overAttrs;
    fcfg.attr_count = 1;
    err = lfs_file_opencfg(&g_directLfs, &file, "af", LFS_O_WRONLY, &fcfg);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_NOSPC, err);

    fcfg.attrs = NULL;
    fcfg.attr_count = 0;
    err = lfs_file_opencfg(&g_directLfs, &file, "trail/", LFS_O_WRONLY | LFS_O_CREAT, &fcfg);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_NOTDIR, err);

    (void)memset_s(longName, sizeof(longName), 'l', sizeof(longName) - 1);
    longName[LFS_NAME_MAX + 1] = '\0';
    err = lfs_file_opencfg(&g_directLfs, &file, longName, LFS_O_WRONLY | LFS_O_CREAT, &fcfg);
    ICUNIT_ASSERT_EQUAL(err, LFS_ERR_NAMETOOLONG, err);

    err = lfs_remove(&g_directLfs, "af");
    ICUNIT_ASSERT_EQUAL(err, 0, err);
    LfsDirectTeardown();
    return POSIX_FS_NO_ERROR;
}

void PosixFsLfsDirectTest(void)
{
    g_directRambdBuf = (uint8_t *)LOS_MemAlloc(LOSCFG_SYS_HEAP_ADDR,
                                               DIRECT_MAX_BLOCKS * DIRECT_ERASE_SIZE);
    if (g_directRambdBuf == NULL) {
        dprintf("PosixFsLfsDirectTest: alloc %u bytes failed, skip\n",
                (UINT32)(DIRECT_MAX_BLOCKS * DIRECT_ERASE_SIZE));
        return;
    }

    RUN_ONE_TESTCASE_M(TestFsLfsDirectTruncate, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectFilePos, TEST_FN_LIB_ARMOPT);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectOpenCfg, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectDirPos, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectAttrs, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectFsStat, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectFsSizeTraverse, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectFsGrow, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectFsGcMkconsistent, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectRambd, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectSuperblockCfg, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsDirectOpenCfgAttrs, TEST_FN_FS_VFS);

    (void)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, g_directRambdBuf);
    g_directRambdBuf = NULL;
}
#else
void PosixFsLfsDirectTest(void)
{
}
#endif
