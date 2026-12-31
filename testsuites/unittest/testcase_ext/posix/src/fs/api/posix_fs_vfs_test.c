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
#include "vfs_operations.h"
#include "vfs_maps.h"
#include "vfs_config.h" /* NR_OPEN_DEFAULT: fd slot count, for the force unmount check */
#include <sys/statfs.h>
#include <sys/socket.h>
#include <sys/ioctl.h>

#ifndef DT_REG
#define DT_REG 8
#endif

#define VFS_TEST_BUF_LEN    1024
#define VFS_TEST_OPEN_MAX   260

static volatile int g_vfsTsUmountFail = 0;
static volatile int g_vfsTsUmount2Fail = 0;
static volatile int g_vfsTsClosedirFail = 0;
static volatile int g_vfsTsReaddirEof = 0;
static volatile off_t g_vfsTsLseekMagic = -1;
static volatile int g_vfsTsLseekCurFail = 0;
static volatile int g_vfsTsMountRo = 0;
static volatile int g_vfsTsMountFail = 0;
static char g_vfsTsBuf[VFS_TEST_BUF_LEN];
static int g_vfsTsMountCnt = 0;

static int VfsTsMount(struct MountPoint *mp, unsigned long mountflags, const void *data)
{
    (void)mountflags;
    (void)data;
    g_vfsTsMountCnt++;
    if (g_vfsTsMountFail) {
        errno = EFAULT;
        return -1;
    }
    if (g_vfsTsMountRo) {
        mp->mWriteEnable = 0;
    }
    return 0;
}

static int VfsTsUmount(struct MountPoint *mp)
{
    (void)mp;
    return g_vfsTsUmountFail ? -1 : 0;
}

static int VfsTsUmount2(struct MountPoint *mp, int flag)
{
    (void)mp;
    (void)flag;
    return g_vfsTsUmount2Fail ? -1 : 0;
}

static int VfsTsStatfs(const char *path, struct statfs *buf)
{
    (void)path;
    buf->f_type = 0x54454653;
    buf->f_bsize = VFS_TEST_BUF_LEN;
    return 0;
}

static int VfsTsOpen(struct File *file, const char *path, int flags)
{
    (void)path;
    (void)flags;
    file->fData = (void *)1;
    return 0;
}

static int VfsTsClose(struct File *file)
{
    (void)file;
    return 0;
}

static ssize_t VfsTsRead(struct File *file, char *buf, size_t len)
{
    size_t n = (file->fOffset + len > sizeof(g_vfsTsBuf)) ? (sizeof(g_vfsTsBuf) - file->fOffset) : len;
    (void)memcpy_s(buf, len, g_vfsTsBuf + file->fOffset, n);
    file->fOffset += n;
    return (ssize_t)n;
}

static ssize_t VfsTsWrite(struct File *file, const char *buf, size_t len)
{
    if (file->fOffset + len > sizeof(g_vfsTsBuf)) {
        return -1;
    }
    (void)memcpy_s(g_vfsTsBuf + file->fOffset, sizeof(g_vfsTsBuf) - file->fOffset, buf, len);
    file->fOffset += len;
    return (ssize_t)len;
}

static off_t VfsTsLseek(struct File *file, off_t off, int whence)
{
    off_t pos;
    if ((whence == SEEK_SET) && (off == g_vfsTsLseekMagic)) {
        return (off_t)-1;
    }
    if ((whence == SEEK_CUR) && (off == 0) && g_vfsTsLseekCurFail) {
        return (off_t)-1;
    }
    pos = (whence == SEEK_CUR) ? (file->fOffset + off) :
          ((whence == SEEK_END) ? ((off_t)sizeof(g_vfsTsBuf) + off) : off);
    if ((pos < 0) || (pos > (off_t)sizeof(g_vfsTsBuf))) {
        return (off_t)-1;
    }
    file->fOffset = pos;
    return pos;
}

static int VfsTsStat(struct MountPoint *mp, const char *path, struct stat *st)
{
    (void)mp;
    (void)path;
    st->st_mode = S_IFREG | 0666;
    st->st_size = 123;
    return 0;
}

static int VfsTsTruncate(struct File *file, off_t length)
{
    (void)file;
    (void)length;
    return 0;
}

static int VfsTsUnlink(struct MountPoint *mp, const char *path)
{
    (void)mp;
    (void)path;
    return 0;
}

static int VfsTsRename(struct MountPoint *mp, const char *oldp, const char *newp)
{
    (void)mp;
    (void)oldp;
    (void)newp;
    return 0;
}

static int VfsTsIoctl(struct File *file, int cmd, unsigned long arg)
{
    (void)file;
    (void)cmd;
    return (int)arg;
}

static int VfsTsSync(struct File *file)
{
    (void)file;
    return 0;
}

static int VfsTsMkdir(struct MountPoint *mp, const char *path)
{
    (void)mp;
    (void)path;
    return 0;
}

static int VfsTsRmdir(struct MountPoint *mp, const char *path)
{
    (void)mp;
    (void)path;
    return 0;
}

static int VfsTsOpendir(struct Dir *dir, const char *path)
{
    (void)path;
    dir->dData = (void *)1;
    g_vfsTsReaddirEof = 0;
    return 0;
}

static int VfsTsReaddir(struct Dir *dir, struct dirent *dent)
{
    (void)dir;
    if (g_vfsTsReaddirEof) {
        return 1;
    }
    (void)strcpy_s(dent->d_name, sizeof(dent->d_name), "ts_entry");
    dent->d_type = DT_REG;
    g_vfsTsReaddirEof = 1;
    return 0;
}

static int VfsTsClosedir(struct Dir *dir)
{
    (void)dir;
    return g_vfsTsClosedirFail ? -1 : 0;
}

static struct MountOps g_vfsTsMops = {
    .mount = VfsTsMount,
    .umount = VfsTsUmount,
    .umount2 = VfsTsUmount2,
    .statfs = VfsTsStatfs,
};

static struct FileOps g_vfsTsFops = {
    .open = VfsTsOpen,
    .close = VfsTsClose,
    .read = VfsTsRead,
    .write = VfsTsWrite,
    .lseek = VfsTsLseek,
    .stat = VfsTsStat,
    .truncate = VfsTsTruncate,
    .unlink = VfsTsUnlink,
    .rename = VfsTsRename,
    .ioctl = VfsTsIoctl,
    .sync = VfsTsSync,
    .opendir = VfsTsOpendir,
    .readdir = VfsTsReaddir,
    .closedir = VfsTsClosedir,
    .mkdir = VfsTsMkdir,
    .rmdir = VfsTsRmdir,
};

static struct MountOps g_vfsMinMops = {
    .mount = VfsTsMount,
    .umount = VfsTsUmount,
    .umount2 = NULL,
    .statfs = NULL,
};

static struct FileOps g_vfsMinFops = {
    .open = VfsTsOpen,
    .close = VfsTsClose,
};

static struct FileOps g_vfsNullCloseFops = {
    .open = VfsTsOpen,
};

static struct MountOps g_vfsDirOpenMops = {
    .mount = VfsTsMount,
    .umount = NULL,
    .umount2 = NULL,
    .statfs = NULL,
};

static struct FileOps g_vfsDirOpenFops = {
    .opendir = VfsTsOpendir,
};

static struct FileOps g_vfsReNullFops = {
    .open = VfsTsOpen,
    .close = VfsTsClose,
    .unlink = VfsTsUnlink,
};

static struct MountOps g_vfsNullUmountMops = {
    .mount = VfsTsMount,
    .umount = NULL,
    .umount2 = NULL,
    .statfs = NULL,
};

static struct FileOps g_vfsNullUmountFops = {
    .open = VfsTsOpen,
    .close = VfsTsClose,
};

/*
 * "forcefs": implements both umount2 and close, so umount2(MNT_FORCE) can be
 * checked for releasing the VFS resources of open files, and the close count
 * shows whether a failed unmount leaves the fds untouched.
 */
static volatile int g_vfsForceCloseCnt = 0; /* fs close callback counter */

static int VfsForceMount(struct MountPoint *mp, unsigned long mountflags, const void *data)
{
    (void)data;
    if ((mountflags & MS_REMOUNT) && (mp->mRefs > 0)) {
        mp->mRefs--;
    }
    return 0;
}

static int VfsForceClose(struct File *file)
{
    if (file->fullPath != NULL) {
        LOSCFG_FS_FREE_HOOK((void *)file->fullPath);
        file->fullPath = NULL;
    }
    file->fMp = NULL;
    g_vfsForceCloseCnt++;
    return 0;
}

static struct MountOps g_vfsForceMops = {
    .mount = VfsForceMount,
    .umount = VfsTsUmount,
    .umount2 = VfsTsUmount2,
    .statfs = NULL,
};

static struct FileOps g_vfsForceFops = {
    .open = VfsTsOpen,
    .close = VfsForceClose,
};

static volatile int g_vfsFdiskCnt = 0;
static volatile int g_vfsFdiskRet = 0;
static char g_vfsFdiskDev[16];
static volatile int g_vfsFdiskPartNum = 0;

static int VfsTsFdisk(const char *dev, int *lengthArray, int partNum)
{
    (void)lengthArray;
    (void)strcpy_s(g_vfsFdiskDev, sizeof(g_vfsFdiskDev), dev);
    g_vfsFdiskPartNum = partNum;
    g_vfsFdiskCnt++;
    return g_vfsFdiskRet;
}

static struct FsManagement g_vfsFdiskMgt = {
    .fdisk = VfsTsFdisk,
    .format = NULL,
};

static struct MountOps g_vfsFdiskMops = {
    .mount = VfsTsMount,
    .umount = VfsTsUmount,
    .umount2 = NULL,
    .statfs = NULL,
};

static struct FileOps g_vfsFdiskFops = {
    .open = VfsTsOpen,
    .close = VfsTsClose,
};

/* @brief Tests TestFsVfsRegister. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsRegister, Function | MediumTest | Level1)
{
    int ret;

    ret = LOS_FsRegister("testfs", &g_vfsTsMops, &g_vfsTsFops, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    }

    ret = LOS_FsRegister("testfs", &g_vfsTsMops, &g_vfsTsFops, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    ret = LOS_FsRegister("littlefs", &g_vfsTsMops, &g_vfsTsFops, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    ret = LOS_FsRegister("badfs", NULL, NULL, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    ret = LOS_FsRegister("rtfs", &g_vfsTsMops, &g_vfsTsFops, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = LOS_FsUnregister("rtfs");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = LOS_FsRegister("rtfs", &g_vfsTsMops, &g_vfsTsFops, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mount(NULL, "/vfsBusy", "rtfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    errno = 0;
    ret = LOS_FsUnregister("rtfs");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);

    ret = umount("/vfsBusy");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = LOS_FsUnregister("rtfs");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    errno = 0;
    ret = LOS_FsUnregister("nofs_such_type");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);

    errno = 0;
    ret = LOS_FsUnregister(NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsMountUmount. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsMountUmount, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    struct stat stAfter = { 0 };

    ret = mount("testdev0", "/vfsA", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mount(NULL, "/vfsA", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);

    /* Target inside an existing mount point is not stackable: EINVAL */
    ret = mount(NULL, "/vfsA/sub", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    ret = mount(NULL, "/vfsB", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open("/vfsA/f0", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = umount("/vfsA");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    g_vfsTsUmountFail = 1;
    ret = umount("/vfsA");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_vfsTsUmountFail = 0;

    ret = umount("/vfsA");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = stat("/vfsA/f0", &stAfter);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = umount("/vfs_no_such_mp");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = umount("/vfsB");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsUmount2. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsUmount2, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    ret = mount(NULL, "/vfsD", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open("/vfsD/f0", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = umount2("/vfsD", 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = umount2("/vfsD", MNT_FORCE);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    g_vfsTsUmount2Fail = 1;
    ret = umount2("/vfsD", 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_vfsTsUmount2Fail = 0;

    ret = umount2("/vfsD", MNT_FORCE);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mount(NULL, "/vfsD", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount2("/vfsD", 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = umount2("/vfs_no_such_mp", MNT_FORCE);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = umount2(NULL, MNT_FORCE);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    return POSIX_FS_NO_ERROR;
}

static struct FsMap *VfsTsEnsureTestFs(void)
{
    struct FsMap *fs = VfsFsMapGet("testfs");

    if (fs == NULL) {
        if (LOS_FsRegister("testfs", &g_vfsTsMops, &g_vfsTsFops, NULL) != 0) {
            return NULL;
        }
        fs = VfsFsMapGet("testfs");
    }
    return fs;
}

/* @brief Tests TestFsVfsUmountSubPath. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsUmountSubPath, Function | MediumTest | Level1)
{
    int ret;

    ICUNIT_ASSERT_NOT_EQUAL(VfsTsEnsureTestFs(), NULL, -1);

    ret = mount(NULL, "/vfsSub", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    errno = 0;
    ret = umount("/vfsSub/child");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    ret = umount("//vfsSub//child");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    ret = umount2("/vfsSub/child", 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    g_vfsTsMountCnt = 0;
    errno = 0;
    ret = mount(NULL, "/vfsSub/child", "testfs", MS_REMOUNT, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    ICUNIT_ASSERT_EQUAL(g_vfsTsMountCnt, 0, g_vfsTsMountCnt);

    errno = 0;
    ret = umount("/vfsSub2");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);

    ret = umount("/vfsSub/");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsFsRefsSymmetric. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsFsRefsSymmetric, Function | MediumTest | Level1)
{
    int ret;
    struct FsMap *fs = VfsTsEnsureTestFs();
    UINT32 before;

    ICUNIT_ASSERT_NOT_EQUAL(fs, NULL, -1);
    before = fs->fsRefs;

    g_vfsTsMountFail = 1;
    ret = mount(NULL, "/vfsFr0", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = mount(NULL, "/vfsFr1", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_vfsTsMountFail = 0;
    ICUNIT_ASSERT_EQUAL((int)fs->fsRefs, (int)before, (int)fs->fsRefs);

    ret = mount(NULL, "/vfsFr2", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL((int)fs->fsRefs, (int)(before + 1), (int)fs->fsRefs);

    ret = umount("/vfsFr2");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL((int)fs->fsRefs, (int)before, (int)fs->fsRefs);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsRemountStatfs. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsRemountStatfs, Function | MediumTest | Level1)
{
    int ret;
    struct statfs sfs = { 0 };

    ret = mount(NULL, "/vfsE", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mount(NULL, "/vfsE", "testfs", MS_REMOUNT, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = statfs("/vfsE", &sfs);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL((int)sfs.f_type, 0x54454653, (int)sfs.f_type);

    ret = statfs("/vfsE", NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = statfs(NULL, &sfs);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = statfs("/vfs_no_such_mp", &sfs);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = statfs(TEST_ROOT, &sfs);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = umount("/vfsE");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsFileOps. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsFileOps, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    off_t off;
    char buf[VFS_TEST_BUF_LEN];
    struct stat st = { 0 };
    DIR *dir = NULL;
    struct dirent *dent = NULL;

    (void)memset_s(g_vfsTsBuf, sizeof(g_vfsTsBuf), 0, sizeof(g_vfsTsBuf));
    ret = mount(NULL, "/vfsC", "testfs", 0, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);
    }

    fd = open("/vfsC/f0", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ret = write(fd, "vfsdata", strlen("vfsdata"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("vfsdata"), ret);
    off = lseek(fd, 0, SEEK_SET);
    ICUNIT_ASSERT_EQUAL((int)off, 0, (int)off);
    ret = read(fd, buf, strlen("vfsdata"));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen("vfsdata"), ret);
    ICUNIT_ASSERT_EQUAL(memcmp(buf, "vfsdata", strlen("vfsdata")), 0, ret);

    ret = ioctl(fd, 0x1, 0x1234);
    ICUNIT_ASSERT_EQUAL(ret, 0x1234, ret);

    ret = ftruncate(fd, 8);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = fsync(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = stat("/vfsC/f0", &st);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL((int)st.st_size, 123, (int)st.st_size);
    ret = fstat(fd, &st);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mkdir("/vfsC/d0", 0777);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    dir = opendir("/vfsC/d0");
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, -1);
    dent = readdir(dir);
    ICUNIT_ASSERT_NOT_EQUAL(dent, NULL, -1);
    ICUNIT_ASSERT_EQUAL(strcmp(dent->d_name, "ts_entry"), 0, dent->d_name[0]);
    dent = readdir(dir);
    ICUNIT_ASSERT_EQUAL(dent, NULL, -1);
    ret = closedir(dir);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    /* closedir failure branch: the DIR, the mount reference and the quota are
     * released even though the call fails */
    g_vfsTsClosedirFail = 1;
    ret = mount(NULL, "/vfsC2", "testfs", 0, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);
    }
    dir = opendir("/vfsC2/d0");
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, -1);
    ret = closedir(dir);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_vfsTsClosedirFail = 0;
    /* Quota returned: opendir right after the failed closedir still works */
    dir = opendir("/vfsC2/d0");
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, -1);
    ret = closedir(dir);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = unlink("/vfsC/f0");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = rename("/vfsC/d0", "/vfsC/d1");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = rmdir("/vfsC/d1");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/vfsC");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/vfsC2");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsRdonlyMp. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsRdonlyMp, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    g_vfsTsMountRo = 1;
    ret = mount(NULL, "/vfsRO", "testfs", 0, NULL);
    g_vfsTsMountRo = 0;
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    fd = open("/vfsRO/f0", O_CREAT | O_WRONLY, 0666);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(errno, EACCES, errno);
    fd = open("/vfsRO/f0", O_WRONLY);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);

    fd = open("/vfsRO/f0", O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = ftruncate(fd, 8);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = fsync(fd);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = umount("/vfsRO");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsEnfile. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsEnfile, Function | MediumTest | Level1)
{
    int ret;
    int i;
    int opened = 0;
    int hitLimit = 0;
    static int fds[VFS_TEST_OPEN_MAX];

    ret = mount(NULL, "/vfsF", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    for (i = 0; i < VFS_TEST_OPEN_MAX; i++) {
        ret = open("/vfsF/lim", O_CREAT | O_RDWR, 0666);
        if (ret == -1) {
            hitLimit = 1;
            break;
        }
        fds[opened++] = ret;
    }
    ICUNIT_GOTO_EQUAL(hitLimit, 1, opened, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENFILE, errno, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(opened < 200, 1, opened, EXIT);

EXIT:
    for (i = 0; i < opened; i++) {
        (void)close(fds[i]);
    }
    ret = umount("/vfsF");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsNullOps. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsNullOps, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char buf[8] = { 0 };
    struct stat st = { 0 };
    DIR *dir = NULL;
    struct dirent *dent = NULL;

    ret = LOS_FsRegister("minfs", &g_vfsMinMops, &g_vfsMinFops, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    }
    ret = LOS_FsRegister("nullclose", &g_vfsMinMops, &g_vfsNullCloseFops, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    }

    ret = mount(NULL, "/vfsG", "minfs", 0, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);
    }

    fd = open("/vfsG/f0", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ret = read(fd, buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = write(fd, "x", 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = lseek(fd, 0, SEEK_SET);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = fsync(fd);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = ioctl(fd, 0x1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = ftruncate(fd, 8);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    /* stat/unlink/mkdir/rmdir/opendir/rename: ENOTSUP */
    ret = stat("/vfsG/f0", &st);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = unlink("/vfsG/f0");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = mkdir("/vfsG/d0", 0777);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = rmdir("/vfsG/d0");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    dir = opendir("/vfsG/d0");
    ICUNIT_ASSERT_EQUAL(dir, NULL, -1);
    ret = rename("/vfsG/a", "/vfsG/b");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = fstat(fd, &st);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mount(NULL, "/vfsH", "nullclose", 0, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);
    }
    fd = open("/vfsH/f0", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = rmdir(NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = LOS_FsRegister("diropen", &g_vfsDirOpenMops, &g_vfsDirOpenFops, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    }
    ret = mount(NULL, "/vfsK", "diropen", 0, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);
    }
    dir = opendir("/vfsK");
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, -1);
    dent = readdir(dir);
    ICUNIT_ASSERT_EQUAL(dent, NULL, -1);
    ret = closedir(dir);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = umount("/vfsK");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = LOS_FsRegister("renull", &g_vfsMinMops, &g_vfsReNullFops, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    }
    ret = mount(NULL, "/vfsL", "renull", 0, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);
    }
    ret = rename("/vfsL/a", "/vfsL/b");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = unlink("/vfsL/a");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = umount("/vfsG");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/vfsL");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/vfsH");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsRenameCross. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsRenameCross, Function | MediumTest | Level1)
{
    int ret;

    ret = mount(NULL, "/vfsI", "testfs", 0, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);
    }

    ret = rename("/no_such_dir/x", TEST_ROOT "/y");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = rename(TEST_ROOT "/FILE1", "/no_such_dir/y");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = rename(TEST_ROOT "/FILE1", "/vfsI/g");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EXDEV, errno);

    ret = umount("/vfsI");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsPreadErr. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsPreadErr, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char buf[8] = { 0 };

    ret = mount(NULL, "/vfsJ", "testfs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    fd = open("/vfsJ/f0", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = write(fd, "abcdefgh", 8);
    ICUNIT_ASSERT_EQUAL(ret, 8, ret);

    g_vfsTsLseekMagic = 0;
    ret = pread(fd, buf, 4, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = pwrite(fd, "X", 1, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_vfsTsLseekMagic = -1;

    ret = lseek(fd, 0, SEEK_SET);
    ICUNIT_ASSERT_EQUAL((int)ret, 0, (int)ret);
    g_vfsTsLseekMagic = 4;
    ret = lseek(fd, 4, SEEK_CUR);
    ICUNIT_ASSERT_EQUAL((int)ret, 4, (int)ret);
    ret = pread(fd, buf, 4, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = pwrite(fd, "X", 1, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_vfsTsLseekMagic = -1;

    ret = pread(fd, buf, 4, 0);
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);

    g_vfsTsLseekCurFail = 1;
    ret = pread(fd, buf, 4, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = pwrite(fd, "X", 1, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    g_vfsTsLseekCurFail = 0;

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = umount("/vfsJ");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsUmountNullOp. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsUmountNullOp, Function | MediumTest | Level0)
{
    int ret;

    ret = LOS_FsRegister("nullumnt", &g_vfsNullUmountMops, &g_vfsNullUmountFops, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    }

    ret = mount(NULL, "/vfsN", "nullumnt", 0, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno);
    }

    ret = umount("/vfsN");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = umount2("/vfsN", MNT_FORCE);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    struct FsMap *nullFs = VfsFsMapGet("nullumnt");
    if (nullFs != NULL) {
        nullFs->fsMops = &g_vfsTsMops;
        (VOID)umount("/vfsN");
    }
    (VOID)LOS_FsUnregister("nullumnt");

    return POSIX_FS_NO_ERROR;
}

/* MNT_FORCE returns the VFS resources of open files; a failed unmount keeps them usable */
/* *
 * @tc.number   SUB_KERNEL_FS_VFS_UMOUNT2_FORCE
 * @tc.name     VfsUmount2Force
 * @tc.desc     MNT_FORCE returns fd slots over repeated rounds; a failed unmount keeps fds open
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsUmount2Force, Function | MediumTest | Level0)
{
    int ret;
    int fd;
    int i;

    ret = LOS_FsRegister("forcefs", &g_vfsForceMops, &g_vfsForceFops, NULL);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    }

    /*
     * Every MNT_FORCE unmount must return the fd slots it invalidated. Running
     * NR_OPEN_DEFAULT + 1 rounds turns a leak of one slot per round into an
     * immediate failure instead of a delayed ENFILE.
     */
    for (i = 0; i < NR_OPEN_DEFAULT + 1; i++) {
        ret = mount(NULL, "/vfsForce", "forcefs", 0, NULL);
        if (ret != 0) {
            ICUNIT_ASSERT_EQUAL(errno, EBUSY, errno); /* left over by a previous round */
        }

        g_vfsForceCloseCnt = 0;
        fd = open("/vfsForce/f0", O_CREAT | O_RDWR, 0666);
        ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd); /* -1 (ENFILE) when slots leak */

        /* Open file holds a reference: plain umount2 fails */
        ret = umount2("/vfsForce", 0);
        ICUNIT_ASSERT_EQUAL(ret, -1, ret);

        /* MS_REMOUNT releases the reference */
        ret = mount(NULL, "/vfsForce", "forcefs", MS_REMOUNT, NULL);
        ICUNIT_ASSERT_EQUAL(ret, 0, ret);

        /*
         * MNT_FORCE returns the fd slots; the fs handle is gone with the
         * volume, so fs close must not be called again.
         */
        ret = umount2("/vfsForce", MNT_FORCE);
        ICUNIT_ASSERT_EQUAL(ret, 0, ret);
        ICUNIT_ASSERT_EQUAL(g_vfsForceCloseCnt, 0, g_vfsForceCloseCnt);

        /* fd is invalid after a force unmount */
        ret = close(fd);
        ICUNIT_ASSERT_EQUAL(ret, -1, ret);

        /* Mount point is gone: umount fails */
        ret = umount("/vfsForce");
        ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    }

    /* A failed unmount must leave open files untouched */
    g_vfsTsUmount2Fail = 1;

    ret = mount(NULL, "/vfsForce", "forcefs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    g_vfsForceCloseCnt = 0;
    fd = open("/vfsForce/f0", O_CREAT | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ret = mount(NULL, "/vfsForce", "forcefs", MS_REMOUNT, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    /* fs umount2 fails: the file must stay open */
    ret = umount2("/vfsForce", MNT_FORCE);
    g_vfsTsUmount2Fail = 0; /* reset the shared flag right away */
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(g_vfsForceCloseCnt, 0, g_vfsForceCloseCnt);

    /* fd still usable: close runs the full path and calls fs close */
    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(g_vfsForceCloseCnt, 1, g_vfsForceCloseCnt);

    /* File closed, the mount point can be unmounted */
    ret = umount("/vfsForce");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (VOID)LOS_FsUnregister("forcefs");

    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsVecLen0. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsVecLen0, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char buf[8] = { 0 };
    struct iovec iov[1] = {0};

    fd = open(TEST_ROOT "/vec0", O_CREAT | O_TRUNC | O_RDWR, 0666);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    iov[0].iov_base = buf;
    iov[0].iov_len = 0;
    errno = 0;
    ret = writev(fd, iov, 1);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(errno, 0, errno);

    errno = 0;
    ret = readv(fd, iov, 1);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(errno, 0, errno);

    errno = 0;
    ret = write(fd, buf, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(errno, 0, errno);

    errno = 0;
    ret = read(fd, buf, 0);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = writev(fd, NULL, 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = writev(fd, iov, 0);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (void)unlink(TEST_ROOT "/vec0");
    return POSIX_FS_NO_ERROR;
}

/* @brief Tests TestFsVfsFdiskCustom. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsFdiskCustom, Function | MediumTest | Level0)
{
    int ret;
    int lengthArray[1] = { VFS_TEST_BUF_LEN };
    int addrArray[1] = { 0 };

    ret = LOS_FsRegister("fdiskfs", &g_vfsFdiskMops, &g_vfsFdiskFops, &g_vfsFdiskMgt);
    if (ret != 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    }

    g_vfsFdiskCnt = 0;
    g_vfsFdiskRet = 0;
    ret = LOS_DiskPartition("fdiskdev", "fdiskfs", lengthArray, addrArray, 1);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(g_vfsFdiskCnt, 1, g_vfsFdiskCnt);
    ret = strcmp(g_vfsFdiskDev, "fdiskdev");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(g_vfsFdiskPartNum, 1, g_vfsFdiskPartNum);

    g_vfsFdiskRet = 0x1234;
    ret = LOS_DiskPartition("fdiskdev", "fdiskfs", lengthArray, addrArray, 1);
    ICUNIT_ASSERT_EQUAL(ret, 0x1234, ret);
    ICUNIT_ASSERT_EQUAL(g_vfsFdiskCnt, 2, g_vfsFdiskCnt);

    (VOID)LOS_FsUnregister("fdiskfs");
    return POSIX_FS_NO_ERROR;
}

#ifdef LOSCFG_NET_LWIP_SACK
/* @brief Tests TestFsVfsSocketFd. */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsVfsSocketFd, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    int on = 1;
    char buf[4] = { 0 };

    fd = socket(AF_INET, SOCK_DGRAM, 0);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    ICUNIT_ASSERT_EQUAL(fd < 256, 0, fd);

    ret = write(fd, "s", 1);
    (void)ret;

    ret = fcntl(fd, F_GETFL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    ret = fcntl(fd, F_SETFL, O_NONBLOCK);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = ioctl(fd, FIONBIO, &on);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    errno = 0;
    ret = read(fd, buf, sizeof(buf));
    (void)ret;

    ret = close(fd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return POSIX_FS_NO_ERROR;
}
#endif

void PosixFsVfsTest(void)
{
    (void)LOS_FsRegister("testfs", &g_vfsTsMops, &g_vfsTsFops, NULL);

#ifdef LOSCFG_NET_LWIP_SACK
    RUN_ONE_TESTCASE_M(TestFsVfsSocketFd, TEST_FN_FS_VFS);
#endif
    RUN_ONE_TESTCASE_M(TestFsVfsRegister, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsMountUmount, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsUmount2, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsUmountSubPath, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsFsRefsSymmetric, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsRemountStatfs, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsFileOps, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsRdonlyMp, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsEnfile, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsNullOps, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsRenameCross, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsPreadErr, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsUmountNullOp, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsUmount2Force, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsFdiskCustom, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsVfsVecLen0, TEST_FN_FS_VFS);
}
