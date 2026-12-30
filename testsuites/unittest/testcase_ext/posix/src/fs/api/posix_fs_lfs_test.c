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
#include <sys/uio.h>
#include <sys/statfs.h>
#include <poll.h>

#ifndef DT_DIR
#define DT_DIR 4
#endif
#ifndef DT_REG
#define DT_REG 8
#endif

#define LFS_PATH_LEN        260
#define LFS_BUF_LEN         1024
#define LFS_SEEK_BOUNDARY   1452
#define LFS_LARGE_SIZE      98305
#define LFS_LARGE_CHUNK     33
#define LFS_ENTRY_NUM       (FS_PRESSURE_ON ? 60 : 4)
#define LFS_OPEN_MAX        100     /* LOSCFG_LFS_MAX_OPEN_FILES */
#define LFS_DIR_OPEN_MAX    11      /* LOSCFG_MAX_OPEN_DIRS(10) + 1 */
#define LFS_PRNG_SEED       1
#define LFS_RW_LEN          20

static UINT32 LfsTestPrng(UINT32 *seed)
{
    *seed = *seed * 1664525 + 1013904223;
    return *seed;
}

/* @brief Tests TestFsLfsPathsVariants. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsPathsVariants, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char path[LFS_PATH_LEN];
    struct stat buf = { 0 };

    ret = mkdir(TEST_ROOT "//psub", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mkdir(TEST_ROOT "/psub/./inner", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = mkdir(TEST_ROOT "/psub/../psub/inner2", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open(TEST_ROOT "//psub//inner//f", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (void)close(fd);

    fd = open(TEST_ROOT "/../psub/inner/f", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);

    fd = open("//" TEST_ROOT "/psub/f2", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);

    ret = stat(TEST_ROOT "/psub/", &buf);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open(TEST_ROOT "/psub/f3/", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    (void)memset_s(path, sizeof(path), 'b', sizeof(path) - 1);
    path[sizeof(path) - 1] = '\0';
    path[0] = '/';
    path[240] = '\0';
    ret = mkdir(TEST_ROOT "/psub/longname", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (void)unlink(TEST_ROOT "/psub/inner/f");
    (void)unlink(TEST_ROOT "/psub/f3");
    (void)rmdir(TEST_ROOT "/psub/inner");
    (void)rmdir(TEST_ROOT "/psub/inner2");
    (void)rmdir(TEST_ROOT "/psub/longname");
    ret = rmdir(TEST_ROOT "/psub");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsSeekBoundary. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsSeekBoundary, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    int i;
    off_t off;
    char rBuf[LFS_BUF_LEN];
    const char *msg = "kittycatcat";

    fd = open(TEST_ROOT "/seekf", O_CREAT | O_TRUNC | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    for (i = 0; i < 132; i++) {
        ret = write(fd, msg, strlen(msg));
        ICUNIT_GOTO_EQUAL(ret, (int)strlen(msg), ret, EXIT);
    }
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open(TEST_ROOT "/seekf", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    {
        const int offsets[] = {0, 255, 256, 257, LFS_SEEK_BOUNDARY - 1, LFS_SEEK_BOUNDARY,
                               LFS_SEEK_BOUNDARY + 5};
        int j;
        for (i = 0; i < (int)(sizeof(offsets) / sizeof(offsets[0])); i++) {
            off = lseek(fd, offsets[i], SEEK_SET);
            ICUNIT_GOTO_EQUAL((int)off, offsets[i], (int)off, EXIT);
            ret = read(fd, rBuf, strlen(msg));
            if (offsets[i] + (int)strlen(msg) <= LFS_SEEK_BOUNDARY) {
                ICUNIT_GOTO_EQUAL(ret, (int)strlen(msg), ret, EXIT);
                for (j = 0; j < (int)strlen(msg); j++) {
                    ICUNIT_GOTO_EQUAL(rBuf[j], msg[(offsets[i] + j) % (int)strlen(msg)], rBuf[j], EXIT);
                }
            } else {
                int expect = (offsets[i] < LFS_SEEK_BOUNDARY) ? (LFS_SEEK_BOUNDARY - offsets[i]) : 0;
                ICUNIT_GOTO_EQUAL(ret, expect, ret, EXIT);
            }
        }
    }

    off = lseek(fd, 0, SEEK_SET);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);
    off = lseek(fd, 100, SEEK_CUR);
    ICUNIT_GOTO_EQUAL((int)off, 100, (int)off, EXIT);
    off = lseek(fd, -30, SEEK_CUR);
    ICUNIT_GOTO_EQUAL((int)off, 70, (int)off, EXIT);

    off = lseek(fd, 0, SEEK_END);
    ICUNIT_GOTO_EQUAL((int)off, LFS_SEEK_BOUNDARY, (int)off, EXIT);
    off = lseek(fd, -(off_t)strlen(msg), SEEK_END);
    ICUNIT_GOTO_EQUAL((int)off, LFS_SEEK_BOUNDARY - (int)strlen(msg), (int)off, EXIT);
    ret = read(fd, rBuf, strlen(msg));
    ICUNIT_GOTO_EQUAL(ret, (int)strlen(msg), ret, EXIT);

    off = lseek(fd, 0, 99);
    ICUNIT_GOTO_EQUAL((int)off, LFS_SEEK_BOUNDARY, (int)off, EXIT);
    off = lseek(fd, -1, SEEK_SET);
    ICUNIT_GOTO_EQUAL((int)off, -1, (int)off, EXIT);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = unlink(TEST_ROOT "/seekf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
EXIT:
    (void)close(fd);
    (void)unlink(TEST_ROOT "/seekf");
    return POSIX_FS_NO_ERROR;
}

#if !defined(LOSCFG_PLATFORM_WS63_M) && !defined(LOSCFG_PLATFORM_HI3322)
/* @brief Tests TestFsLfsFileLarge. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsFileLarge, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    UINT32 prng = LFS_PRNG_SEED;
    UINT32 cmpPrng = LFS_PRNG_SEED;
    size_t i;
    size_t chunk;
    size_t total = 0;
    char wBuf[LFS_BUF_LEN];
    char rBuf[LFS_BUF_LEN];
    struct stat buf = { 0 };

    fd = open(TEST_ROOT "/largef", O_CREAT | O_TRUNC | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    while (total < LFS_LARGE_SIZE) {
        chunk = (LFS_LARGE_SIZE - total > LFS_LARGE_CHUNK) ? LFS_LARGE_CHUNK : (LFS_LARGE_SIZE - total);
        for (i = 0; i < chunk; i++) {
            wBuf[i] = (char)(LfsTestPrng(&prng) & 0xff);
        }
        ret = write(fd, wBuf, chunk);
        ICUNIT_GOTO_EQUAL(ret, (int)chunk, ret, EXIT);
        total += chunk;
    }
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = stat(TEST_ROOT "/largef", &buf);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((int)buf.st_size, LFS_LARGE_SIZE, (int)buf.st_size, EXIT);

    fd = open(TEST_ROOT "/largef", O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    total = 0;
    while (total < LFS_LARGE_SIZE) {
        chunk = (LFS_LARGE_SIZE - total > 512) ? 512 : (LFS_LARGE_SIZE - total);
        ret = read(fd, rBuf, chunk);
        ICUNIT_GOTO_EQUAL(ret, (int)chunk, ret, EXIT);
        for (i = 0; i < chunk; i++) {
            if (rBuf[i] != (char)(LfsTestPrng(&cmpPrng) & 0xff)) {
                ICUNIT_GOTO_EQUAL(1, 0, (int)total, EXIT);
            }
        }
        total += chunk;
    }
    ret = read(fd, rBuf, 1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = unlink(TEST_ROOT "/largef");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
EXIT:
    (void)close(fd);
    (void)unlink(TEST_ROOT "/largef");
    return POSIX_FS_NO_ERROR;
}
#endif

/* @brief Tests TestFsLfsEntriesInterspersed. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsEntriesInterspersed, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    int i;
    int cnt = 0;
    char path[LFS_PATH_LEN];
    DIR *dir = NULL;
    struct dirent *entry = NULL;

    ret = mkdir(TEST_ROOT "/entries", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    for (i = 0; i < LFS_ENTRY_NUM; i++) {
        ret = snprintf_s(path, sizeof(path), sizeof(path) - 1, TEST_ROOT "/entries/e%03d", i);
        ICUNIT_GOTO_EQUAL(ret > 0, 1, ret, EXIT1);
        fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT1);
        ret = write(fd, "entrydata", strlen("entrydata"));
        ICUNIT_GOTO_EQUAL(ret, (int)strlen("entrydata"), ret, EXIT1);
        (void)close(fd);
    }

    for (i = 0; i < LFS_ENTRY_NUM; i += 2) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1, TEST_ROOT "/entries/e%03d", i);
        ret = unlink(path);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT1);
    }

    for (i = 0; i < LFS_ENTRY_NUM; i += 4) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1, TEST_ROOT "/entries/e%03d", i);
        fd = open(path, O_CREAT | O_WRONLY, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT1);
        (void)close(fd);
    }

    dir = opendir(TEST_ROOT "/entries");
    ICUNIT_GOTO_NOT_EQUAL(dir, NULL, dir, EXIT1);
    while ((entry = readdir(dir)) != NULL) {
        if ((strcmp(entry->d_name, ".") == 0) || (strcmp(entry->d_name, "..") == 0)) {
            continue;
        }
        cnt++;
    }
    (void)closedir(dir);
    ICUNIT_ASSERT_EQUAL(cnt, LFS_ENTRY_NUM - LFS_ENTRY_NUM / 2 + LFS_ENTRY_NUM / 4, cnt);

    ret = rmdir(TEST_ROOT "/entries");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    for (i = 0; i < LFS_ENTRY_NUM; i++) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1, TEST_ROOT "/entries/e%03d", i);
        (void)unlink(path);
    }
    ret = rmdir(TEST_ROOT "/entries");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
EXIT1:
    for (i = 0; i < LFS_ENTRY_NUM; i++) {
        (void)snprintf_s(path, sizeof(path), sizeof(path) - 1, TEST_ROOT "/entries/e%03d", i);
        (void)unlink(path);
    }
    (void)rmdir(TEST_ROOT "/entries");
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsOpenFlagMatrix. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsOpenFlagMatrix, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char buf[LFS_RW_LEN];

    fd = open(TEST_ROOT "/flagf", O_CREAT | O_EXCL | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "flagdata", strlen("flagdata"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("flagdata"), ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open(TEST_ROOT "/flagf", O_CREAT | O_EXCL | O_WRONLY, 0666);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(errno, EEXIST, errno);

    fd = open(TEST_ROOT "/flagf", O_TRUNC | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open(TEST_ROOT "/flagf", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = read(fd, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)close(fd);

    fd = open(TEST_ROOT "/flagf", O_CREAT | O_APPEND | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "aa", 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    (void)lseek(fd, 0, SEEK_SET);
    ret = write(fd, "bb", 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open(TEST_ROOT "/flagf", O_RDWR);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = read(fd, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ret = write(fd, "cc", 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    (void)close(fd);

    fd = open(TEST_ROOT, O_RDONLY);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);

    fd = open(TEST_ROOT "/no_such_file", O_RDONLY);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);

    ret = unlink(TEST_ROOT "/flagf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsErrnoPaths. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsErrnoPaths, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    ret = mkdir(TEST_ROOT "/errdir", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mkdir(TEST_ROOT "/errdir", 0777);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = unlink(TEST_ROOT "/errdir/nothing");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);

    ret = rename(TEST_ROOT "/errdir/nothing", TEST_ROOT "/errdir/dst");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    fd = open(TEST_ROOT "/errdir/f1", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "f1data", strlen("f1data"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("f1data"), ret);
    (void)close(fd);
    fd = open(TEST_ROOT "/errdir/f2", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "f2data", strlen("f2data"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("f2data"), ret);
    (void)close(fd);
    ret = rename(TEST_ROOT "/errdir/f1", TEST_ROOT "/errdir/f2");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = rmdir(TEST_ROOT "/errdir/nothing");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = mkdir(TEST_ROOT "/errdir/d0", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = rename(TEST_ROOT "/errdir/f2", TEST_ROOT "/errdir/d0");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = rename(TEST_ROOT "/errdir/d0", TEST_ROOT "/errdir/f2");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    (void)close(open(TEST_ROOT "/errdir/d0/inner", O_CREAT | O_WRONLY, 0666));
    ret = mkdir(TEST_ROOT "/errdir/d1", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)close(open(TEST_ROOT "/errdir/d1/inner", O_CREAT | O_WRONLY, 0666));
    ret = rename(TEST_ROOT "/errdir/d0", TEST_ROOT "/errdir/d1");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    (void)unlink(TEST_ROOT "/errdir/f2");
    (void)unlink(TEST_ROOT "/errdir/d0/inner");
    (void)unlink(TEST_ROOT "/errdir/d1/inner");
    (void)rmdir(TEST_ROOT "/errdir/d0");
    (void)rmdir(TEST_ROOT "/errdir/d1");
    ret = rmdir(TEST_ROOT "/errdir");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsReaddirTypes. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsReaddirTypes, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    int cntFile = 0;
    int cntDir = 0;
    DIR *dir = NULL;
    struct dirent *entry = NULL;

    ret = mkdir(TEST_ROOT "/typed", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = mkdir(TEST_ROOT "/typed/sub", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open(TEST_ROOT "/typed/regf", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "ty", 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    (void)close(fd);

    dir = opendir(TEST_ROOT "/typed");
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, dir);
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            ICUNIT_ASSERT_EQUAL(entry->d_type, DT_DIR, entry->d_type);
            cntDir++;
            continue;
        }
        if (strcmp(entry->d_name, "sub") == 0) {
            ICUNIT_ASSERT_EQUAL(entry->d_type, DT_DIR, entry->d_type);
            cntDir++;
        } else {
            ICUNIT_ASSERT_EQUAL(entry->d_type, DT_REG, entry->d_type);
            ICUNIT_ASSERT_EQUAL(entry->d_reclen, 2, entry->d_reclen);
            cntFile++;
        }
    }
    ret = closedir(dir);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(cntDir, 3, cntDir);  /* 3: . .. sub */
    ICUNIT_ASSERT_EQUAL(cntFile, 1, cntFile);

    dir = opendir(TEST_ROOT "/typed/regf");
    ICUNIT_ASSERT_EQUAL(dir, NULL, dir);

    (void)unlink(TEST_ROOT "/typed/regf");
    (void)rmdir(TEST_ROOT "/typed/sub");
    ret = rmdir(TEST_ROOT "/typed");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsFcntl. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsFcntl, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    fd = open(TEST_ROOT "/fcntlf", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ret = fcntl(fd, F_GETFL);
    ICUNIT_ASSERT_EQUAL(ret & O_ACCMODE, O_RDWR, ret);

    ret = fcntl(fd, F_SETFL, O_APPEND);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = fcntl(fd, F_GETFL);
    ICUNIT_ASSERT_EQUAL(ret & O_APPEND, O_APPEND, ret);
    ret = fcntl(fd, F_SETFL, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = fcntl(fd, 999);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = fcntl(0, F_GETFL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = unlink(TEST_ROOT "/fcntlf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsIoctlPoll. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsIoctlPoll, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    int pipeFd[2] = { -1, -1 };
    char buf[4] = { 0 };
    struct pollfd pfd;

    fd = open(TEST_ROOT "/pollf", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ret = ioctl(fd, 0x1234);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = ioctl(0, 0x1234);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    pfd.fd = fd;
    pfd.events = POLLIN;
    pfd.revents = 0;
    ret = poll(&pfd, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENODEV, errno);

    ret = pipe(pipeFd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    pfd.fd = pipeFd[0];
    pfd.events = POLLIN;
    pfd.revents = 0;
    ret = poll(&pfd, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = write(pipeFd[1], "p", 1);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ret = read(pipeFd[0], buf, 1);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    (void)close(pipeFd[0]);
    (void)close(pipeFd[1]);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = unlink(TEST_ROOT "/pollf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRwEdge. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRwEdge, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    int fd2;
    char buf[LFS_RW_LEN];

    fd = open(TEST_ROOT "/edgef", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ret = read(fd, NULL, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = read(fd, buf, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = write(fd, NULL, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = write(fd, buf, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = lseek(0, 0, SEEK_SET);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = close(-1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = close(9999);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    fd2 = open(TEST_ROOT "/edgef2", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd2, -1, fd2);
    ret = close(fd2);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = close(fd2);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open(TEST_ROOT "/edgef", O_WRONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = read(fd, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EACCES, errno);

    (void)close(fd);
    fd = open(TEST_ROOT "/edgef", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "x", 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EACCES, errno);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)unlink(TEST_ROOT "/edgef");
    (void)unlink(TEST_ROOT "/edgef2");
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsReadvWritev. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsReadvWritev, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char b0[LFS_RW_LEN];
    char b1[LFS_RW_LEN];
    struct iovec iov[2] = {0};

    fd = open(TEST_ROOT "/iovf", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    (void)strcpy_s(b0, sizeof(b0), "AAA");
    (void)strcpy_s(b1, sizeof(b1), "BBB");
    iov[0].iov_base = b0;
    iov[0].iov_len = 3;
    iov[1].iov_base = b1;
    iov[1].iov_len = 3;
    ret = writev(fd, iov, 2);
    ICUNIT_ASSERT_EQUAL(ret, 6, ret);

    ret = writev(fd, iov, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = writev(fd, iov, 5);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = writev(fd, NULL, 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    iov[0].iov_len = (size_t)-1;
    ret = writev(fd, iov, 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    iov[0].iov_len = 3;

    (void)memset_s(b0, sizeof(b0), 0, sizeof(b0));
    (void)memset_s(b1, sizeof(b1), 0, sizeof(b1));
    iov[0].iov_base = b0;
    iov[0].iov_len = 2;
    iov[1].iov_base = b1;
    iov[1].iov_len = 2;
    ret = lseek(fd, 0, SEEK_SET);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = readv(fd, iov, 2);
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ICUNIT_ASSERT_EQUAL(b0[0], 'A', b0[0]);
    ICUNIT_ASSERT_EQUAL(b0[1], 'A', b0[1]);
    ICUNIT_ASSERT_EQUAL(b1[0], 'A', b1[0]);
    ICUNIT_ASSERT_EQUAL(b1[1], 'B', b1[1]);

    iov[0].iov_len = 8;
    iov[1].iov_len = 8;
    ret = readv(fd, iov, 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);

    ret = readv(fd, iov, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = readv(fd, NULL, 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    iov[0].iov_len = 0;
    iov[1].iov_len = 0;
    ret = readv(fd, iov, 2);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = unlink(TEST_ROOT "/iovf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsPreadPwrite. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsPreadPwrite, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    off_t off;
    char buf[LFS_RW_LEN];

    fd = open(TEST_ROOT "/pf", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "0123456789", 10);
    ICUNIT_ASSERT_EQUAL(ret, 10, ret);

    ret = pread(fd, buf, 4, 2);
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ICUNIT_ASSERT_EQUAL(memcmp(buf, "2345", 4), 0, ret);
    off = lseek(fd, 0, SEEK_CUR);
    ICUNIT_ASSERT_EQUAL((int)off, 10, (int)off);

    ret = pread(fd, buf, 4, 100);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pwrite(fd, "XY", 2, 4);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    off = lseek(fd, 0, SEEK_CUR);
    ICUNIT_ASSERT_EQUAL((int)off, 10, (int)off);

    ret = pread(fd, buf, 10, 0);
    ICUNIT_ASSERT_EQUAL(ret, 10, ret);
    ICUNIT_ASSERT_EQUAL(memcmp(buf, "0123XY6789", 10), 0, ret);

    (void)close(fd);
    fd = open(TEST_ROOT "/pf", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = pwrite(fd, "Z", 1, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EACCES, errno);

    (void)close(fd);
    fd = open(TEST_ROOT "/pf", O_WRONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = pread(fd, buf, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EACCES, errno);

    ret = pread(-1, buf, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = pwrite(fd, NULL, 1, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = unlink(TEST_ROOT "/pf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsAccessRemove. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsAccessRemove, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    fd = open(TEST_ROOT "/accf", O_CREAT | O_TRUNC | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "acc", 3);
    ICUNIT_ASSERT_EQUAL(ret, 3, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = access(TEST_ROOT "/accf", F_OK);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = access(TEST_ROOT "/accf", R_OK);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EACCES, errno);
    ret = access(TEST_ROOT "/accf", W_OK);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = access(TEST_ROOT "/accf", X_OK);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = access(TEST_ROOT "/no_such_path", F_OK);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = remove(TEST_ROOT "/rmf");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    (void)close(open(TEST_ROOT "/rmf", O_CREAT | O_WRONLY, 0666));
    ret = remove(TEST_ROOT "/rmf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = remove(TEST_ROOT "/rmf");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    (void)unlink(TEST_ROOT "/accf");
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsOpendirLimit. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsOpendirLimit, Function | MediumTest | Level1)
{
    int ret;
    int i;
    int opened = 0;
    int hitLimit = 0;
    DIR *dir = NULL;
    static DIR *dirs[LFS_DIR_OPEN_MAX + 2];

    for (i = 0; i < LFS_DIR_OPEN_MAX + 2; i++) {
        dir = opendir(TEST_ROOT);
        if (dir == NULL) {
            hitLimit = 1;
            break;
        }
        dirs[opened++] = dir;
    }
    ICUNIT_ASSERT_EQUAL(hitLimit, 1, opened);
    ICUNIT_ASSERT_EQUAL(errno, ENFILE, errno);
    ICUNIT_ASSERT_NOT_EQUAL(opened < 8, 1, opened);

    for (i = 0; i < opened; i++) {
        ret = closedir(dirs[i]);
        ICUNIT_ASSERT_EQUAL(ret, 0, ret);
        dirs[i] = NULL;
    }

    dir = opendir(TEST_ROOT);
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, -1);
    ret = closedir(dir);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsOpenFileLimit. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsOpenFileLimit, Function | MediumTest | Level1)
{
    int ret;
    int i;
    int opened = 0;
    int hitLimit = 0;
    static int fds[LFS_OPEN_MAX + 160];

    for (i = 0; i < LFS_OPEN_MAX + 160; i++) {
        ret = open(TEST_ROOT "/limf", O_CREAT | O_RDWR, 0666);
        if (ret == -1) {
            hitLimit = 1;
            break;
        }
        fds[opened++] = ret;
    }
    ICUNIT_GOTO_EQUAL(hitLimit, 1, opened, EXIT);
    ICUNIT_GOTO_EQUAL((errno == ENFILE || errno == ENOMEM), 1, errno, EXIT);

EXIT:
    for (i = 0; i < opened; i++) {
        (void)close(fds[i]);
    }
    ret = unlink(TEST_ROOT "/limf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_LFS_FTRUNCATE
 * @tc.name     LfsFtruncate
 * @tc.desc     ftruncate to zero, to a valid length, and the read-only branch (littlefs has no truncate and returns ENOTSUP)
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsFtruncate, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    fd = open(TEST_ROOT "/trf", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ret = ftruncate(fd, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENOTSUP, errno);

    ret = ftruncate(fd, 100);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    (void)close(fd);

    fd = open(TEST_ROOT "/trf", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = ftruncate(fd, 100);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EACCES, errno);

    ret = ftruncate(-1, 100);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = unlink(TEST_ROOT "/trf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsStatVariants. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsStatVariants, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    struct stat st = { 0 };

    ret = mkdir(TEST_ROOT "/stdir", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open(TEST_ROOT "/stdir/stf", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "stat", 4);
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = stat(TEST_ROOT "/stdir/stf", &st);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(st.st_mode & S_IFMT, S_IFREG, st.st_mode);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, 4, (int)st.st_size);

    ret = stat(TEST_ROOT "/stdir", &st);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(st.st_mode & S_IFMT, S_IFDIR, st.st_mode);

    ret = lstat(TEST_ROOT "/stdir/stf", &st);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open(TEST_ROOT "/stdir/stf", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = fstat(fd, &st);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, 4, (int)st.st_size);

    ret = stat(NULL, &st);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = stat("", &st);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = stat(TEST_ROOT "/stdir/stf", NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = stat(TEST_ROOT "/no_such_file", &st);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = fstat(0, &st);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    static char longPath[PATH_MAX + 2] = { 0 };
    (void)memset_s(longPath, sizeof(longPath), 'a', sizeof(longPath) - 1);
    longPath[0] = '/';
    longPath[PATH_MAX + 1] = '\0';
    ret = stat(longPath, &st);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENAMETOOLONG, errno);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)unlink(TEST_ROOT "/stdir/stf");
    ret = rmdir(TEST_ROOT "/stdir");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsFsync. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsFsync, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    fd = open(TEST_ROOT "/syncf", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "sync", 4);
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ret = fsync(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = fsync(0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = fsync(-1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = unlink(TEST_ROOT "/syncf");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsLfsRemountEnosys. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsLfsRemountEnosys, Function | MediumTest | Level1)
{
    int ret;
    struct PartitionCfg dummyCfg = { 0 };

    ret = mount(NULL, TEST_ROOT, "littlefs", MS_REMOUNT, &dummyCfg);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENOSYS, errno);

    ret = access(TEST_ROOT, F_OK);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

void PosixFsLfsTest(void)
{
    RUN_ONE_TESTCASE_M(TestFsLfsRemountEnosys, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsPathsVariants, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsSeekBoundary, TEST_FN_FS_VFS);
#if !defined(LOSCFG_PLATFORM_WS63_M) && !defined(LOSCFG_PLATFORM_HI3322)
    RUN_ONE_TESTCASE_M(TestFsLfsFileLarge, TEST_FN_FS_VFS);
#endif
    RUN_ONE_TESTCASE_M(TestFsLfsEntriesInterspersed, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsOpenFlagMatrix, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsErrnoPaths, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsReaddirTypes, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsFcntl, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsIoctlPoll, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsRwEdge, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsReadvWritev, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsPreadPwrite, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsAccessRemove, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsOpendirLimit, TEST_FN_FS_VFS);
#if !defined(LOSCFG_PLATFORM_WS63_M)
    RUN_ONE_TESTCASE_M(TestFsLfsOpenFileLimit, TEST_FN_FS_VFS);
#endif
    RUN_ONE_TESTCASE_M(TestFsLfsFtruncate, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsStatVariants, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsLfsFsync, TEST_FN_FS_VFS);
}
