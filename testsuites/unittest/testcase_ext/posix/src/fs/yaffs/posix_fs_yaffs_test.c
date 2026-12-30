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

/* musl dirent.h exposes DT_REG/DT_DIR only under _GNU_SOURCE/_BSD_SOURCE
 * (dirent.h:40-49); this suite asserts readdir d_type. */
#define _GNU_SOURCE

#include "posix_test.h"
#include "kernel_test.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/uio.h>

#include <securec.h>
#include "los_memory.h"

#define YAFFS_TEST_ROOT          "/boot"

#define YAFFS_FILE0              YAFFS_TEST_ROOT"/yaffs_api_f0"
#define YAFFS_FILE1              YAFFS_TEST_ROOT"/yaffs_api_f1"
#define YAFFS_FILE2              YAFFS_TEST_ROOT"/yaffs_api_f2"
#define YAFFS_FILE3              YAFFS_TEST_ROOT"/yaffs_api_f3"
#define YAFFS_FILE4              YAFFS_TEST_ROOT"/yaffs_api_f4"
#define YAFFS_DIR0               YAFFS_TEST_ROOT"/yaffs_api_d0"
#define YAFFS_DIR1               YAFFS_TEST_ROOT"/yaffs_api_d1"
#define YAFFS_FILE_IN_DIR        YAFFS_DIR0"/yaffs_api_f0"
#define YAFFS_FILE_REN_SRC       YAFFS_TEST_ROOT"/yaffs_api_rs"
#define YAFFS_FILE_REN_DST       YAFFS_TEST_ROOT"/yaffs_api_rd"
#define YAFFS_DIR_REN_SRC        YAFFS_TEST_ROOT"/yaffs_api_ds"
#define YAFFS_DIR_REN_DST        YAFFS_TEST_ROOT"/yaffs_api_dd"
#define YAFFS_FILE_LONG          YAFFS_TEST_ROOT"/yaffs_api_long"
#define YAFFS_FILE_SPARSE        YAFFS_TEST_ROOT"/yaffs_api_sp"
#define YAFFS_FILE_CROSS         YAFFS_TEST_ROOT"/yaffs_api_cb"
#define YAFFS_FILE_PX            YAFFS_TEST_ROOT"/yaffs_api_px"
#define YAFFS_FILE_IOV           YAFFS_TEST_ROOT"/yaffs_api_iov"
#define YAFFS_FILE_TRU           YAFFS_TEST_ROOT"/yaffs_api_tru"
#define YAFFS_FILE_DUAL          YAFFS_TEST_ROOT"/yaffs_api_du"

#define YAFFS_MODE               0666
#define YAFFS_RW_LEN             512
#define YAFFS_CHUNK_LEN          (16U * 1024U)
#define YAFFS_CROSS_TOTAL        (160U * 1024U)
#define YAFFS_EREASE_SIZE        (128U * 1024U)  /* DS35M1GA erase block */

static unsigned char g_ytWbuf[YAFFS_CHUNK_LEN];
static unsigned char g_ytRbuf[YAFFS_CHUNK_LEN];

LITE_TEST_SUIT(Posix, PosixYaffs, PosixYaffsFuncTestSuite);

static void YaffsFillPattern(unsigned char *buf, unsigned int len, unsigned char seed)
{
    unsigned int i;

    for (i = 0; i < len; i++) {
        buf[i] = (unsigned char)(i * 7U + seed);
    }
}

static int YaffsMakeFile(const char *path, unsigned int len, unsigned char seed)
{
    int fd;

    fd = open(path, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    if (fd < 0) {
        return fd;
    }
    YaffsFillPattern(g_ytWbuf, len, seed);
    if (write(fd, g_ytWbuf, len) != (ssize_t)len) {
        (void)close(fd);
        return -1;
    }
    return fd;
}

static void YaffsCleanupAll(void)
{
    static const char *const files[] = {
        YAFFS_FILE0, YAFFS_FILE1, YAFFS_FILE2, YAFFS_FILE3, YAFFS_FILE4,
        YAFFS_FILE_IN_DIR, YAFFS_FILE_REN_SRC, YAFFS_FILE_REN_DST,
        YAFFS_FILE_LONG, YAFFS_FILE_SPARSE, YAFFS_FILE_CROSS,
        YAFFS_FILE_PX, YAFFS_FILE_IOV, YAFFS_FILE_TRU, YAFFS_FILE_DUAL,
    };
    static const char *const dirs[] = {
        YAFFS_DIR0, YAFFS_DIR1, YAFFS_DIR_REN_SRC, YAFFS_DIR_REN_DST,
    };
    unsigned int i;

    for (i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        (void)remove(files[i]);
    }
    for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        (void)rmdir(dirs[i]);
    }
}

/* ============================ G2 open/close ============================ */

/* @brief Tests testYaffsOpenCreateClose. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsOpenCreateClose, Function | MediumTest | Level1)
{
    int fd;
    int ret;
    struct stat st;

    (void)remove(YAFFS_FILE0);
    fd = open(YAFFS_FILE0, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = stat(YAFFS_FILE0, &st);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, 0, (int)st.st_size);

    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsOpenExclExist. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsOpenExclExist, Function | MediumTest | Level1)
{
    int fd;
    int fd2;
    struct stat st;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, YAFFS_RW_LEN, 0x11);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    fd2 = open(YAFFS_FILE0, O_CREAT | O_EXCL | O_RDWR, YAFFS_MODE);
    printf("yaffs O_EXCL exist: fd=%d errno=%d\n", fd2, errno);
    ICUNIT_ASSERT_EQUAL(fd2, -1, fd2);

    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE0, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, YAFFS_RW_LEN, (int)st.st_size);

    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsOpenRdonlyNoent. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsOpenRdonlyNoent, Function | MediumTest | Level1)
{
    int fd;

    (void)remove(YAFFS_FILE0);
    errno = 0;
    fd = open(YAFFS_FILE0, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);
    return 0;
}

/* @brief Tests testYaffsOpenBadPath. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsOpenBadPath, Function | MediumTest | Level1)
{
    int fd;

    fd = open(NULL, O_CREAT | O_RDWR, YAFFS_MODE);
    printf("yaffs open NULL: fd=%d errno=%d\n", fd, errno);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);

    fd = open("", O_CREAT | O_RDWR, YAFFS_MODE);
    printf("yaffs open empty: fd=%d errno=%d\n", fd, errno);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);
    return 0;
}

/* @brief Tests testYaffsOpenDir. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsOpenDir, Function | MediumTest | Level1)
{
    int fd;

    fd = open(YAFFS_TEST_ROOT, O_RDWR, YAFFS_MODE);
    printf("yaffs open dir: fd=%d errno=%d\n", fd, errno);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    return 0;
}

/* @brief Tests testYaffsOpenDualFd. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsOpenDualFd, Function | MediumTest | Level1)
{
    int fd1;
    int fd2;
    ssize_t n;

    (void)remove(YAFFS_FILE_DUAL);
    YaffsFillPattern(g_ytWbuf, YAFFS_RW_LEN, 0x22);
    fd1 = open(YAFFS_FILE_DUAL, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd1, -1, fd1);
    fd2 = open(YAFFS_FILE_DUAL, O_RDWR, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd2, -1, fd2);

    n = write(fd1, g_ytWbuf, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL((int)n, YAFFS_RW_LEN, (int)n);

    ICUNIT_ASSERT_EQUAL((int)lseek(fd2, 0, SEEK_SET), 0, (int)errno);
    n = read(fd2, g_ytRbuf, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL((int)n, YAFFS_RW_LEN, (int)n);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytWbuf, g_ytRbuf, YAFFS_RW_LEN), 0, errno);

    ICUNIT_ASSERT_EQUAL(close(fd1), 0, fd1);
    ICUNIT_ASSERT_EQUAL(close(fd2), 0, fd2);
    (void)remove(YAFFS_FILE_DUAL);
    return 0;
}

/* @brief Tests testYaffsCloseTwice. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsCloseTwice, Function | MediumTest | Level1)
{
    int fd;
    int ret;

    (void)remove(YAFFS_FILE0);
    fd = open(YAFFS_FILE0, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    errno = 0;
    ret = close(fd);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    errno = 0;
    ret = (int)read(fd, g_ytRbuf, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    errno = 0;
    ret = (int)write(fd, g_ytWbuf, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    return 0;
}

/* ============================ G3 read/write ============================ */

/* @brief Tests testYaffsRwPattern. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRwPattern, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, YAFFS_RW_LEN, 0x33);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    fd = open(YAFFS_FILE0, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    YaffsFillPattern(g_ytRbuf, YAFFS_RW_LEN, 0x33);
    n = read(fd, g_ytWbuf, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL((int)n, YAFFS_RW_LEN, (int)n);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytWbuf, g_ytRbuf, YAFFS_RW_LEN), 0, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsRwZeroLen. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRwZeroLen, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;

    (void)remove(YAFFS_FILE0);
    fd = open(YAFFS_FILE0, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    n = write(fd, g_ytWbuf, 0);
    ICUNIT_ASSERT_EQUAL((int)n, 0, (int)n);
    n = read(fd, g_ytRbuf, 0);
    ICUNIT_ASSERT_EQUAL((int)n, 0, (int)n);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsRwNullBuf. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRwNullBuf, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;

    (void)remove(YAFFS_FILE0);
    fd = open(YAFFS_FILE0, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    errno = 0;
    n = write(fd, NULL, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL((int)n, -1, (int)n);

    errno = 0;
    n = read(fd, NULL, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL((int)n, -1, (int)n);

    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsRwEof. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRwEof, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, YAFFS_RW_LEN, 0x44);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    n = read(fd, g_ytRbuf, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL((int)n, 0, (int)n);
    n = read(fd, g_ytRbuf, 16);
    ICUNIT_ASSERT_EQUAL((int)n, 0, (int)n);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsRwAppend. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRwAppend, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;
    struct stat st;

    (void)remove(YAFFS_FILE0);
    fd = open(YAFFS_FILE0, O_CREAT | O_WRONLY | O_TRUNC | O_APPEND, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    YaffsFillPattern(g_ytWbuf, 64, 0x55);
    n = write(fd, g_ytWbuf, 64);
    ICUNIT_ASSERT_EQUAL((int)n, 64, (int)n);
    n = write(fd, g_ytWbuf, 64);
    ICUNIT_ASSERT_EQUAL((int)n, 64, (int)n);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE0, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, 128, (int)st.st_size);

    fd = open(YAFFS_FILE0, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    n = read(fd, g_ytRbuf, sizeof(g_ytRbuf));
    ICUNIT_ASSERT_EQUAL((int)n, 128, (int)n);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytRbuf, g_ytWbuf, 64), 0, errno);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytRbuf + 64, g_ytWbuf, 64), 0, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsRwCrossBlock. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRwCrossBlock, Function | MediumTest | Level1)
{
    int fd;
    unsigned int seg;
    ssize_t n;

    (void)remove(YAFFS_FILE_CROSS);
    fd = open(YAFFS_FILE_CROSS, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    for (seg = 0; seg < YAFFS_CROSS_TOTAL / YAFFS_CHUNK_LEN; seg++) {
        YaffsFillPattern(g_ytWbuf, YAFFS_CHUNK_LEN, (unsigned char)(seg + 1));
        n = write(fd, g_ytWbuf, YAFFS_CHUNK_LEN);
        if (n != (ssize_t)YAFFS_CHUNK_LEN) {
            printf("yaffs cross write seg %u FAIL (%d) errno=%d\n", seg, (int)n, errno);
            ICUNIT_ASSERT_EQUAL((int)n, YAFFS_CHUNK_LEN, (int)n);
        }
    }
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    fd = open(YAFFS_FILE_CROSS, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    for (seg = 0; seg < YAFFS_CROSS_TOTAL / YAFFS_CHUNK_LEN; seg++) {
        YaffsFillPattern(g_ytRbuf, YAFFS_CHUNK_LEN, (unsigned char)(seg + 1));
        n = read(fd, g_ytWbuf, YAFFS_CHUNK_LEN);
        if ((n != (ssize_t)YAFFS_CHUNK_LEN) ||
            (memcmp(g_ytWbuf, g_ytRbuf, YAFFS_CHUNK_LEN) != 0)) {
            printf("yaffs cross verify seg %u FAIL (%d) errno=%d\n", seg, (int)n, errno);
            ICUNIT_ASSERT_EQUAL((int)n, YAFFS_CHUNK_LEN, (int)n);
        }
    }
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    (void)remove(YAFFS_FILE_CROSS);
    return 0;
}

/* ============================ G4 lseek ============================ */

/* @brief Tests testYaffsLseekModes. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsLseekModes, Function | MediumTest | Level1)
{
    int fd;
    off_t off;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, YAFFS_RW_LEN, 0x66);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    off = lseek(fd, 10, SEEK_SET);
    ICUNIT_ASSERT_EQUAL((int)off, 10, (int)off);
    off = lseek(fd, 5, SEEK_CUR);
    ICUNIT_ASSERT_EQUAL((int)off, 15, (int)off);
    off = lseek(fd, 0, SEEK_END);
    ICUNIT_ASSERT_EQUAL((int)off, YAFFS_RW_LEN, (int)off);
    off = lseek(fd, -16, SEEK_END);
    ICUNIT_ASSERT_EQUAL((int)off, YAFFS_RW_LEN - 16, (int)off);
    off = lseek(fd, 0, SEEK_CUR);
    ICUNIT_ASSERT_EQUAL((int)off, YAFFS_RW_LEN - 16, (int)off);

    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsLseekNegative. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsLseekNegative, Function | MediumTest | Level1)
{
    int fd;
    off_t off;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, YAFFS_RW_LEN, 0x77);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    errno = 0;
    off = lseek(fd, -1, SEEK_SET);
    printf("yaffs lseek negative: off=%d errno=%d\n", (int)off, errno);
    ICUNIT_ASSERT_EQUAL((int)off, -1, (int)off);

    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsLseekBeyond. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsLseekBeyond, Function | MediumTest | Level1)
{
    int fd;
    off_t off;
    ssize_t n;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, YAFFS_RW_LEN, 0x88);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    off = lseek(fd, (off_t)(YAFFS_RW_LEN + 1024), SEEK_SET);
    ICUNIT_ASSERT_EQUAL((int)off, YAFFS_RW_LEN + 1024, (int)off);
    n = read(fd, g_ytRbuf, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL((int)n, 0, (int)n);

    ICUNIT_ASSERT_EQUAL((int)lseek(fd, -8, SEEK_END), YAFFS_RW_LEN - 8, (int)errno);
    n = read(fd, g_ytRbuf, 8);
    ICUNIT_ASSERT_EQUAL((int)n, 8, (int)n);
    YaffsFillPattern(g_ytWbuf, YAFFS_RW_LEN, 0x88);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytRbuf, g_ytWbuf + YAFFS_RW_LEN - 8, 8), 0, errno);

    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsSparseHole. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsSparseHole, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;
    struct stat st;
    unsigned int i;
    int holeIsZero = 1;

    (void)remove(YAFFS_FILE_SPARSE);
    fd = open(YAFFS_FILE_SPARSE, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    YaffsFillPattern(g_ytWbuf, 16, 0x99);
    ICUNIT_ASSERT_EQUAL((int)write(fd, g_ytWbuf, 16), 16, errno);
    ICUNIT_ASSERT_EQUAL((int)lseek(fd, 1024, SEEK_CUR), 1040, (int)errno);
    YaffsFillPattern(g_ytWbuf, 16, 0xAA);
    ICUNIT_ASSERT_EQUAL((int)write(fd, g_ytWbuf, 16), 16, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE_SPARSE, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, 1056, (int)st.st_size);

    fd = open(YAFFS_FILE_SPARSE, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    n = read(fd, g_ytRbuf, 16);
    ICUNIT_ASSERT_EQUAL((int)n, 16, (int)n);
    YaffsFillPattern(g_ytWbuf, 16, 0x99);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytRbuf, g_ytWbuf, 16), 0, errno);

    n = read(fd, g_ytRbuf, 1024);
    ICUNIT_ASSERT_EQUAL((int)n, 1024, (int)n);
    for (i = 0; i < 1024U; i++) {
        if (g_ytRbuf[i] != 0) {
            holeIsZero = 0;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(holeIsZero, 1, (int)g_ytRbuf[0]);

    n = read(fd, g_ytRbuf, 16);
    ICUNIT_ASSERT_EQUAL((int)n, 16, (int)n);
    YaffsFillPattern(g_ytWbuf, 16, 0xAA);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytRbuf, g_ytWbuf, 16), 0, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    (void)remove(YAFFS_FILE_SPARSE);
    return 0;
}

/* ============================ G5 stat/lstat/fstat ============================ */

/* @brief Tests testYaffsStatFile. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsStatFile, Function | MediumTest | Level1)
{
    int fd;
    struct stat st;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, 100, 0x01);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE0, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((st.st_mode & S_IFMT), S_IFREG, (int)(st.st_mode & S_IFMT));
    ICUNIT_ASSERT_EQUAL((int)st.st_size, 100, (int)st.st_size);

    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsStatDir. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsStatDir, Function | MediumTest | Level1)
{
    struct stat st;

    ICUNIT_ASSERT_EQUAL(stat(YAFFS_TEST_ROOT, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((st.st_mode & S_IFMT), S_IFDIR, (int)(st.st_mode & S_IFMT));

    (void)rmdir(YAFFS_DIR0);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);
    ICUNIT_ASSERT_EQUAL(stat(YAFFS_DIR0, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((st.st_mode & S_IFMT), S_IFDIR, (int)(st.st_mode & S_IFMT));
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), 0, errno);
    return 0;
}

/* @brief Tests testYaffsStatNoent. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsStatNoent, Function | MediumTest | Level1)
{
    struct stat st;

    (void)remove(YAFFS_FILE0);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE0, &st), -1, errno);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);

    errno = 0;
    ICUNIT_ASSERT_EQUAL(stat(NULL, &st), -1, errno);
    return 0;
}

/* @brief Tests testYaffsFstatLstat. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsFstatLstat, Function | MediumTest | Level1)
{
    int fd;
    struct stat st1;
    struct stat st2;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, 200, 0x02);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE0, &st1), 0, errno);
    ICUNIT_ASSERT_EQUAL(fstat(fd, &st2), 0, errno);
    ICUNIT_ASSERT_EQUAL((int)st2.st_size, (int)st1.st_size, (int)st2.st_size);
    ICUNIT_ASSERT_EQUAL((int)st2.st_size, 200, (int)st2.st_size);

    ICUNIT_ASSERT_EQUAL(lstat(YAFFS_FILE0, &st2), 0, errno);
    ICUNIT_ASSERT_EQUAL((int)st2.st_size, 200, (int)st2.st_size);

    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsStatMountRoot. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsStatMountRoot, Function | MediumTest | Level1)
{
    struct stat st;

    ICUNIT_ASSERT_EQUAL(stat(YAFFS_TEST_ROOT, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((st.st_mode & S_IFMT), S_IFDIR, (int)(st.st_mode & S_IFMT));
    return 0;
}


/* @brief Tests testYaffsMkdirRmdir. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsMkdirRmdir, Function | MediumTest | Level1)
{
    (void)rmdir(YAFFS_DIR0);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), 0, errno);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), -1, errno);
    return 0;
}

/* @brief Tests testYaffsMkdirExist. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsMkdirExist, Function | MediumTest | Level1)
{
    (void)rmdir(YAFFS_DIR0);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), -1, errno);
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), 0, errno);
    return 0;
}

/* @brief Tests testYaffsMkdirNoParent. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsMkdirNoParent, Function | MediumTest | Level1)
{
    (void)rmdir(YAFFS_DIR0);
    (void)rmdir(YAFFS_DIR1);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0"/missing/yaffs_api_x", YAFFS_MODE), -1, errno);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);
    return 0;
}

/* @brief Tests testYaffsRmdirNonEmpty. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRmdirNonEmpty, Function | MediumTest | Level1)
{
    int fd;

    (void)rmdir(YAFFS_DIR0);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);
    fd = open(YAFFS_FILE_IN_DIR, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    errno = 0;
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), -1, errno);

    ICUNIT_ASSERT_EQUAL(remove(YAFFS_FILE_IN_DIR), 0, errno);
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), 0, errno);
    return 0;
}

/* @brief Tests testYaffsRmdirRoot. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRmdirRoot, Function | MediumTest | Level1)
{
    errno = 0;
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_TEST_ROOT), -1, errno);
    return 0;
}

/* @brief Tests testYaffsReaddirCount. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsReaddirCount, Function | MediumTest | Level1)
{
    DIR *dir;
    struct dirent *ent;
    struct stat st;
    int found[7] = {0};
    int i;
    int total = 0;

#define YRC_SNAP(tag) printf("[YRCLk] %s used=%u\n", (tag), LOS_MemTotalUsedGet(m_aucSysMem0))
    YRC_SNAP("entry");
    for (i = 0; i < 5; i++) {
        (void)remove(YAFFS_FILE0);
    }
    for (i = 0; i < 5; i++) {
        char path[64];
        int fd;
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "%s/yaffs_api_n%d", YAFFS_TEST_ROOT, i);
        fd = YaffsMakeFile(path, 32, (unsigned char)i);
        ICUNIT_ASSERT_NOT_EQUAL(fd, -1, errno);
        ICUNIT_ASSERT_EQUAL(close(fd), 0, errno);
    }
    (void)rmdir(YAFFS_DIR0);
    (void)rmdir(YAFFS_DIR1);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR1, YAFFS_MODE), 0, errno);
    YRC_SNAP("post-mk");
    dir = opendir(YAFFS_TEST_ROOT);
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, 0);
    while ((ent = readdir(dir)) != NULL) {
        if ((strcmp(ent->d_name, ".") == 0) || (strcmp(ent->d_name, "..") == 0)) {
            continue;
        }
        total++;
        for (i = 0; i < 5; i++) {
            char name[32];
            (void)snprintf_s(name, sizeof(name), sizeof(name) - 1, "yaffs_api_n%d", i);
            if (strcmp(ent->d_name, name) == 0) {
                found[i] = 1;
                ICUNIT_ASSERT_EQUAL(ent->d_type, DT_REG, (int)ent->d_type);
            }
        }
        if (strcmp(ent->d_name, "yaffs_api_d0") == 0) {
            found[5] = 1;
            ICUNIT_ASSERT_EQUAL(ent->d_type, DT_DIR, (int)ent->d_type);
        }
        if (strcmp(ent->d_name, "yaffs_api_d1") == 0) {
            found[6] = 1;
            ICUNIT_ASSERT_EQUAL(ent->d_type, DT_DIR, (int)ent->d_type);
        }
    }
    ICUNIT_ASSERT_EQUAL(closedir(dir), 0, errno);
    YRC_SNAP("post-dir");

    for (i = 0; i < 7; i++) {
        if (found[i] == 0) {
            printf("yaffs readdir miss item %d (total=%d)\n", i, total);
        }
        ICUNIT_ASSERT_EQUAL(found[i], 1, i);
    }

    for (i = 0; i < 5; i++) {
        char path[64];
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1,
                         "%s/yaffs_api_n%d", YAFFS_TEST_ROOT, i);
        ICUNIT_ASSERT_EQUAL(remove(path), 0, errno);
    }
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), 0, errno);
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR1), 0, errno);
    YRC_SNAP("post-rm");
    (void)st;
    return 0;
}

/* @brief Tests testYaffsDirEmptyEof. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsDirEmptyEof, Function | MediumTest | Level1)
{
    DIR *dir;
    struct dirent *ent;

    (void)rmdir(YAFFS_DIR0);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);

    dir = opendir(YAFFS_DIR0);
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, 0);
    ent = readdir(dir);
    if (ent != NULL) {
        if ((strcmp(ent->d_name, ".") == 0) || (strcmp(ent->d_name, "..") == 0)) {
            ent = readdir(dir);
        }
    }
    ICUNIT_ASSERT_EQUAL(ent == NULL, 1, 0);
    ICUNIT_ASSERT_EQUAL(closedir(dir), 0, errno);
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), 0, errno);
    return 0;
}

/* @brief Tests testYaffsClosedirTwice. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsClosedirTwice, Function | MediumTest | Level1)
{
    DIR *dir;

    (void)rmdir(YAFFS_DIR0);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);
    dir = opendir(YAFFS_DIR0);
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, 0);
    ICUNIT_ASSERT_EQUAL(closedir(dir), 0, errno);

    dir = opendir(YAFFS_DIR0);
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, 0);
    ICUNIT_ASSERT_EQUAL(closedir(dir), 0, errno);
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), 0, errno);
    return 0;
}

/* @brief Tests testYaffsLongName. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsLongName, Function | MediumTest | Level1)
{
    char path[512];
    char name[300];
    int fd;
    DIR *dir;

    (void)memset_s(name, sizeof(name), 'x', sizeof(name));
    name[100] = '\0';
    (void)memcpy_s(name, 11, "yaffs_api_L", 10);
    (void)snprintf_s(path, sizeof(path), sizeof(path) - 1, "%s/%s", YAFFS_TEST_ROOT, name);
    fd = open(path, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    ICUNIT_ASSERT_EQUAL(remove(path), 0, errno);

    name[255] = '\0';
    (void)snprintf_s(path, sizeof(path), sizeof(path) - 1, "%s/%s", YAFFS_TEST_ROOT, name);
    errno = 0;
    fd = open(path, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    printf("yaffs long 255: fd=%d errno=%d\n", fd, errno);
    if (fd >= 0) {
        ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
        ICUNIT_ASSERT_EQUAL(remove(path), 0, errno);
    }

    dir = opendir(NULL);
    ICUNIT_ASSERT_EQUAL(dir == NULL, 1, 0);
    return 0;
}

/* ============================ G7 rename ============================ */

/* @brief Tests testYaffsRenameFile. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRenameFile, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;
    struct stat st;

    (void)remove(YAFFS_FILE_REN_SRC);
    (void)remove(YAFFS_FILE_REN_DST);
    fd = YaffsMakeFile(YAFFS_FILE_REN_SRC, YAFFS_RW_LEN, 0xB1);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    ICUNIT_ASSERT_EQUAL(rename(YAFFS_FILE_REN_SRC, YAFFS_FILE_REN_DST), 0, errno);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE_REN_SRC, &st), -1, errno);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);

    fd = open(YAFFS_FILE_REN_DST, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    YaffsFillPattern(g_ytRbuf, YAFFS_RW_LEN, 0xB1);
    n = read(fd, g_ytWbuf, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL((int)n, YAFFS_RW_LEN, (int)n);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytWbuf, g_ytRbuf, YAFFS_RW_LEN), 0, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    (void)remove(YAFFS_FILE_REN_DST);
    return 0;
}

/* @brief Tests testYaffsRenameOverwrite. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRenameOverwrite, Function | MediumTest | Level1)
{
    int fd;
    struct stat st;

    (void)remove(YAFFS_FILE_REN_SRC);
    (void)remove(YAFFS_FILE_REN_DST);
    fd = YaffsMakeFile(YAFFS_FILE_REN_SRC, YAFFS_RW_LEN, 0xB2);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    fd = YaffsMakeFile(YAFFS_FILE_REN_DST, 32, 0x00);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    ICUNIT_ASSERT_EQUAL(rename(YAFFS_FILE_REN_SRC, YAFFS_FILE_REN_DST), 0, errno);
    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE_REN_DST, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, YAFFS_RW_LEN, (int)st.st_size);

    (void)remove(YAFFS_FILE_REN_DST);
    return 0;
}

/* @brief Tests testYaffsRenameDir. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRenameDir, Function | MediumTest | Level1)
{
    (void)rmdir(YAFFS_DIR_REN_SRC);
    (void)rmdir(YAFFS_DIR_REN_DST);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR_REN_SRC, YAFFS_MODE), 0, errno);

    ICUNIT_ASSERT_EQUAL(rename(YAFFS_DIR_REN_SRC, YAFFS_DIR_REN_DST), 0, errno);
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR_REN_DST), 0, errno);
    return 0;
}

/* @brief Tests testYaffsRenameBad. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRenameBad, Function | MediumTest | Level1)
{
    (void)remove(YAFFS_FILE_REN_SRC);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(rename(YAFFS_FILE_REN_SRC, YAFFS_FILE_REN_DST), -1, errno);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(rename(YAFFS_FILE_REN_SRC, NULL), -1, errno);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(rename(NULL, YAFFS_FILE_REN_DST), -1, errno);
    return 0;
}

/* ============================ G8 unlink/remove/access ============================ */

/* @brief Tests testYaffsUnlinkFile. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsUnlinkFile, Function | MediumTest | Level1)
{
    int fd;
    struct stat st;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, 64, 0xC1);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    ICUNIT_ASSERT_EQUAL(unlink(YAFFS_FILE0), 0, errno);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE0, &st), -1, errno);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);
    return 0;
}

/* @brief Tests testYaffsUnlinkBad. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsUnlinkBad, Function | MediumTest | Level1)
{
    (void)remove(YAFFS_FILE0);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(unlink(YAFFS_FILE0), -1, errno);

    errno = 0;
    ICUNIT_ASSERT_EQUAL(unlink(NULL), -1, errno);

    (void)rmdir(YAFFS_DIR0);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(unlink(YAFFS_DIR0), -1, errno);
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), 0, errno);
    return 0;
}

/* @brief Tests testYaffsRemoveBoth. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRemoveBoth, Function | MediumTest | Level1)
{
    int fd;
    int ret;
    struct stat st;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, 64, 0xC2);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    ICUNIT_ASSERT_EQUAL(remove(YAFFS_FILE0), 0, errno);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(stat(YAFFS_FILE0, &st), -1, errno);

    (void)rmdir(YAFFS_DIR0);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);
    ret = remove(YAFFS_DIR0);
    printf("yaffs remove empty dir: ret=%d errno=%d\n", ret, errno);
    ICUNIT_ASSERT_EQUAL(rmdir(YAFFS_DIR0), 0, errno);
    return 0;
}

/* @brief Tests testYaffsRemoveNonEmpty. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRemoveNonEmpty, Function | MediumTest | Level1)
{
    int fd;
    int ret;

    (void)rmdir(YAFFS_DIR0);
    ICUNIT_ASSERT_EQUAL(mkdir(YAFFS_DIR0, YAFFS_MODE), 0, errno);
    fd = open(YAFFS_FILE_IN_DIR, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    errno = 0;
    ret = remove(YAFFS_DIR0);
    printf("yaffs remove non-empty dir: ret=%d errno=%d\n", ret, errno);

    (void)remove(YAFFS_FILE_IN_DIR);
    (void)remove(YAFFS_DIR0);
    (void)rmdir(YAFFS_DIR0);
    return 0;
}

/* @brief Tests testYaffsAccess. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsAccess, Function | MediumTest | Level1)
{
    int fd;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, 64, 0xC3);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    ICUNIT_ASSERT_EQUAL(access(YAFFS_FILE0, F_OK), 0, errno);
    ICUNIT_ASSERT_EQUAL(access(YAFFS_FILE0, R_OK), 0, errno);
    ICUNIT_ASSERT_EQUAL(access(YAFFS_FILE0, W_OK), 0, errno);

    errno = 0;
    ICUNIT_ASSERT_EQUAL(access(YAFFS_FILE0, X_OK), -1, errno);

    (void)remove(YAFFS_FILE0);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(access(YAFFS_FILE0, F_OK), -1, errno);
    return 0;
}

/* ============================ G9 fsync/ftruncate ============================ */

/* @brief Tests testYaffsFsync. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsFsync, Function | MediumTest | Level1)
{
    int fd;

    (void)remove(YAFFS_FILE0);
    fd = open(YAFFS_FILE0, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL((int)write(fd, "x", 1), 1, errno);
    ICUNIT_ASSERT_EQUAL(fsync(fd), 0, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    errno = 0;
    ICUNIT_ASSERT_EQUAL(fsync(fd), -1, errno);
    (void)remove(YAFFS_FILE0);
    return 0;
}

/* @brief Tests testYaffsFtruncateShrink. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsFtruncateShrink, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;
    struct stat st;

    (void)remove(YAFFS_FILE_TRU);
    fd = YaffsMakeFile(YAFFS_FILE_TRU, YAFFS_RW_LEN, 0xD1);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ICUNIT_ASSERT_EQUAL(ftruncate(fd, 100), 0, errno);
    ICUNIT_ASSERT_EQUAL(fstat(fd, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, 100, (int)st.st_size);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    fd = open(YAFFS_FILE_TRU, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    YaffsFillPattern(g_ytRbuf, YAFFS_RW_LEN, 0xD1);
    n = read(fd, g_ytWbuf, YAFFS_RW_LEN);
    ICUNIT_ASSERT_EQUAL((int)n, 100, (int)n);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytWbuf, g_ytRbuf, 100), 0, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    (void)remove(YAFFS_FILE_TRU);
    return 0;
}

/* @brief Tests testYaffsFtruncateGrow. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsFtruncateGrow, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;
    struct stat st;

    (void)remove(YAFFS_FILE_TRU);
    fd = YaffsMakeFile(YAFFS_FILE_TRU, 64, 0xD2);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ICUNIT_ASSERT_EQUAL(ftruncate(fd, 512), 0, errno);
    ICUNIT_ASSERT_EQUAL(fstat(fd, &st), 0, errno);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, 512, (int)st.st_size);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    fd = open(YAFFS_FILE_TRU, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    n = read(fd, g_ytRbuf, 512);
    ICUNIT_ASSERT_EQUAL((int)n, 512, (int)n);
    YaffsFillPattern(g_ytWbuf, 64, 0xD2);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytRbuf, g_ytWbuf, 64), 0, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    (void)remove(YAFFS_FILE_TRU);
    return 0;
}

/* @brief Tests testYaffsFtruncateBad. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsFtruncateBad, Function | MediumTest | Level1)
{
    int fd;
    int rd;

    (void)remove(YAFFS_FILE0);
    fd = YaffsMakeFile(YAFFS_FILE0, 64, 0xD3);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    errno = 0;
    ICUNIT_ASSERT_EQUAL(ftruncate(fd, 0), 0, errno);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(ftruncate(fd, -1), -1, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    rd = open(YAFFS_FILE0, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(rd, -1, rd);
    errno = 0;
    ICUNIT_ASSERT_EQUAL(ftruncate(rd, 32), -1, errno);
    ICUNIT_ASSERT_EQUAL(close(rd), 0, rd);

    errno = 0;
    ICUNIT_ASSERT_EQUAL(ftruncate(rd, 32), -1, errno);
    (void)remove(YAFFS_FILE0);
    return 0;
}

/* ============================ G10 pread/pwrite/readv/writev ============================ */

/* @brief Tests testYaffsPreadOffset. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsPreadOffset, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;
    off_t off;

    (void)remove(YAFFS_FILE_PX);
    fd = YaffsMakeFile(YAFFS_FILE_PX, YAFFS_RW_LEN, 0xE1);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ICUNIT_ASSERT_EQUAL((int)lseek(fd, 32, SEEK_SET), 32, (int)errno);
    n = pread(fd, g_ytRbuf, 16, 256);
    ICUNIT_ASSERT_EQUAL((int)n, 16, (int)n);
    off = lseek(fd, 0, SEEK_CUR);
    ICUNIT_ASSERT_EQUAL((int)off, 32, (int)off);

    YaffsFillPattern(g_ytWbuf, YAFFS_RW_LEN, 0xE1);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytRbuf, g_ytWbuf + 256, 16), 0, errno);

    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE_PX);
    return 0;
}

/* @brief Tests testYaffsPwriteOffset. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsPwriteOffset, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;
    off_t off;

    (void)remove(YAFFS_FILE_PX);
    fd = YaffsMakeFile(YAFFS_FILE_PX, YAFFS_RW_LEN, 0xE2);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ICUNIT_ASSERT_EQUAL((int)lseek(fd, 16, SEEK_SET), 16, (int)errno);
    YaffsFillPattern(g_ytWbuf, 16, 0x5A);
    n = pwrite(fd, g_ytWbuf, 16, 128);
    ICUNIT_ASSERT_EQUAL((int)n, 16, (int)n);
    off = lseek(fd, 0, SEEK_CUR);
    ICUNIT_ASSERT_EQUAL((int)off, 16, (int)off);

    errno = 0;
    n = pread(fd, NULL, 16, 0);
    ICUNIT_ASSERT_EQUAL((int)n, -1, (int)n);
    errno = 0;
    n = pwrite(fd, NULL, 16, 0);
    ICUNIT_ASSERT_EQUAL((int)n, -1, (int)n);

    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE_PX);
    return 0;
}

/* @brief Tests testYaffsRwv. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRwv, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;
    struct iovec wiov[3];
    struct iovec riov[3];

    (void)remove(YAFFS_FILE_IOV);
    fd = open(YAFFS_FILE_IOV, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    YaffsFillPattern(g_ytWbuf, 96, 0xE3);
    wiov[0].iov_base = g_ytWbuf;
    wiov[0].iov_len = 32;
    wiov[1].iov_base = g_ytWbuf + 32;
    wiov[1].iov_len = 32;
    wiov[2].iov_base = g_ytWbuf + 64;
    wiov[2].iov_len = 32;
    n = writev(fd, wiov, 3);
    ICUNIT_ASSERT_EQUAL((int)n, 96, (int)n);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    fd = open(YAFFS_FILE_IOV, O_RDONLY, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (void)memset_s(g_ytRbuf, sizeof(g_ytRbuf), 0, 96);
    riov[0].iov_base = g_ytRbuf;
    riov[0].iov_len = 32;
    riov[1].iov_base = g_ytRbuf + 32;
    riov[1].iov_len = 32;
    riov[2].iov_base = g_ytRbuf + 64;
    riov[2].iov_len = 32;
    n = readv(fd, riov, 3);
    ICUNIT_ASSERT_EQUAL((int)n, 96, (int)n);
    ICUNIT_ASSERT_EQUAL(memcmp(g_ytRbuf, g_ytWbuf, 96), 0, errno);
    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);

    (void)remove(YAFFS_FILE_IOV);
    return 0;
}

/* @brief Tests testYaffsRwvBad. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsRwvBad, Function | MediumTest | Level1)
{
    int fd;
    ssize_t n;
    struct iovec iov[1];

    (void)remove(YAFFS_FILE_IOV);
    fd = open(YAFFS_FILE_IOV, O_CREAT | O_RDWR | O_TRUNC, YAFFS_MODE);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    iov[0].iov_base = g_ytWbuf;
    iov[0].iov_len = 0;
    errno = 0;
    n = readv(fd, iov, 1);
    ICUNIT_ASSERT_EQUAL((int)n, 0, (int)n);
    ICUNIT_ASSERT_EQUAL(errno, 0, errno);

    errno = 0;
    n = readv(fd, NULL, 0);
    ICUNIT_ASSERT_EQUAL((int)n, -1, (int)n);

    ICUNIT_ASSERT_EQUAL(close(fd), 0, fd);
    (void)remove(YAFFS_FILE_IOV);
    return 0;
}

/* ============================ G11 statfs ============================ */

/* @brief Tests testYaffsStatfsBasic. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsStatfsBasic, Function | MediumTest | Level1)
{
    struct statfs st;

    ICUNIT_ASSERT_EQUAL(statfs(YAFFS_TEST_ROOT, &st), 0, errno);
    printf("yaffs statfs: bsize=%u blocks=%u free=%u\n",
           (unsigned)st.f_bsize, (unsigned)st.f_blocks, (unsigned)st.f_bfree);
    ICUNIT_ASSERT_EQUAL((int)st.f_bsize, 2048, (int)st.f_bsize);
    return 0;
}

/* @brief Tests testYaffsStatfsCapacity. */
LITE_TEST_CASE(PosixYaffsFuncTestSuite, testYaffsStatfsCapacity, Function | MediumTest | Level1)
{
    struct statfs st;
    unsigned long long gotBytes;
    unsigned long long expectBytes = 51ULL * 131072ULL;

    ICUNIT_ASSERT_EQUAL(statfs(YAFFS_TEST_ROOT, &st), 0, errno);
    gotBytes = (unsigned long long)st.f_bsize * (unsigned long long)st.f_blocks;
    printf("yaffs capacity: got %lluKB expect %lluKB\n",
           gotBytes / 1024ULL, expectBytes / 1024ULL);
    ICUNIT_ASSERT_EQUAL(gotBytes <= expectBytes, 1, 0);
    ICUNIT_ASSERT_EQUAL(gotBytes >= expectBytes / 2ULL, 1, 0);
    return 0;
}


static void PosixYaffsOpenTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsOpenCreateClose, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testYaffsOpenExclExist, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testYaffsOpenRdonlyNoent, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testYaffsOpenBadPath, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsOpenDir, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsOpenDualFd, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsCloseTwice, TEST_FN_FS_VFS);
}

static void PosixYaffsRwTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsRwPattern, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRwZeroLen, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRwNullBuf, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRwEof, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testYaffsRwAppend, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRwCrossBlock, TEST_FN_FS_VFS);
}

static void PosixYaffsLseekTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsLseekModes, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsLseekNegative, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testYaffsLseekBeyond, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsSparseHole, TEST_FN_FS_VFS);
}

static void PosixYaffsStatTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsStatFile, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testYaffsStatDir, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsStatNoent, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsFstatLstat, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsStatMountRoot, TEST_FN_FS_VFS);
}

static void PosixYaffsDirTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsMkdirRmdir, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsMkdirExist, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsMkdirNoParent, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRmdirNonEmpty, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRmdirRoot, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsReaddirCount, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsDirEmptyEof, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsClosedirTwice, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsLongName, TEST_FN_FS_VFS);
}

static void PosixYaffsRenameTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsRenameFile, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRenameOverwrite, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testYaffsRenameDir, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRenameBad, TEST_FN_FS_VFS);
}

static void PosixYaffsUnlinkTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsUnlinkFile, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsUnlinkBad, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRemoveBoth, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testYaffsRemoveNonEmpty, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testYaffsAccess, TEST_FN_FS_VFS);
}

static void PosixYaffsSyncTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsFsync, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsFtruncateShrink, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsFtruncateGrow, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsFtruncateBad, TEST_FN_FS_VFS);
}

static void PosixYaffsPioTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsPreadOffset, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsPwriteOffset, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRwv, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsRwvBad, TEST_FN_FS_VFS);
}

static void PosixYaffsStatfsTest(void)
{
    RUN_ONE_TESTCASE_M(testYaffsStatfsBasic, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testYaffsStatfsCapacity, TEST_FN_FS_VFS);
}

void PosixFsYaffsTest(void)
{
    if (TestYaffsVolumeEnsure() != 0) {
        printf("PosixFsYaffsTest: yaffs volume unavailable, skip\n");
        return;
    }

    PosixYaffsOpenTest();
    PosixYaffsRwTest();
    PosixYaffsLseekTest();
    PosixYaffsStatTest();
    PosixYaffsDirTest();
    PosixYaffsRenameTest();
    PosixYaffsUnlinkTest();
    PosixYaffsSyncTest();
    PosixYaffsPioTest();
    PosixYaffsStatfsTest();

    YaffsCleanupAll();
    (void)TestYaffsVolumeRelease();
    return;
}
