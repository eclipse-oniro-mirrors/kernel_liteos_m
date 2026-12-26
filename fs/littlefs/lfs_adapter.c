/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2022 Huawei Device Co., Ltd. All rights reserved.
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

#define _GNU_SOURCE 1
#include "lfs_adapter.h"
#include "los_config.h"
#include "vfs_files.h"
#include "vfs_operations.h"
#include "vfs_partition.h"
#include "vfs_maps.h"
#include "vfs_mount.h"
#include "securec.h"
#include "los_fs.h"

/*
 * Per-mount block backend: device, block callbacks and partition number.
 * Keeping them out of file-level globals lets several littlefs mounts
 * coexist without their block I/O crossing over.
 */
struct LfsBlockCtx {
    int (*readFunc)(int partition, UINT32 *offset, void *buf, UINT32 size);
    int (*writeFunc)(int partition, UINT32 *offset, const void *buf, UINT32 size);
    int (*eraseFunc)(int partition, UINT32 offset, UINT32 size);
    struct DeviceDesc *device;   /* device giving the partition base address */
    int partNo;
};

/*
 * Device bound to a mount point, decided when that mount point is mounted for
 * the first time. The device table is head-inserted, so a mount(NULL, ...)
 * carries no source device and the newest registered device wins; without this
 * memory a volume registered later (a test fixture registering its own device)
 * would take over the partition base of every existing mount point on its next
 * remount. Device entries live for the whole boot, so cached pointers stay
 * valid.
 */
#define LFS_DEV_BIND_MAX    16
#define LFS_DEV_PATH_MAX    32

static struct {
    char path[LFS_DEV_PATH_MAX];
    struct DeviceDesc *device;
} g_lfsDevBind[LFS_DEV_BIND_MAX];
static UINT32 g_lfsDevBindNum = 0;

static struct DeviceDesc *LfsDevBindFind(const char *mpPath)
{
    UINT32 i;

    if (mpPath == NULL) {
        return NULL;
    }
    for (i = 0; i < g_lfsDevBindNum; i++) {
        if (strcmp(g_lfsDevBind[i].path, mpPath) == 0) {
            return g_lfsDevBind[i].device;
        }
    }
    return NULL;
}

static void LfsDevBindSet(const char *mpPath, struct DeviceDesc *device)
{
    size_t len;
    UINT32 i;

    if ((mpPath == NULL) || (device == NULL)) {
        return;
    }
    for (i = 0; i < g_lfsDevBindNum; i++) {
        if (strcmp(g_lfsDevBind[i].path, mpPath) == 0) {
            g_lfsDevBind[i].device = device;
            return;
        }
    }
    if (g_lfsDevBindNum >= LFS_DEV_BIND_MAX) {
        return;
    }
    len = strlen(mpPath);
    if (len >= LFS_DEV_PATH_MAX) {
        return;
    }
    if (memcpy_s(g_lfsDevBind[g_lfsDevBindNum].path, LFS_DEV_PATH_MAX, mpPath, len + 1) != EOK) {
        return;
    }
    g_lfsDevBind[g_lfsDevBindNum].device = device;
    g_lfsDevBindNum++;
}

static struct DeviceDesc *LfsFindDeviceByName(const char *devName)
{
    struct DeviceDesc *device = NULL;

    if (devName == NULL) {
        return NULL;
    }
    for (device = getDeviceList(); device != NULL; device = device->dNext) {
        if ((device->dFsType != NULL) && (strcmp(device->dFsType, "littlefs") == 0) &&
            (device->dDev != NULL) && (strcmp(device->dDev, devName) == 0)) {
            return device;
        }
    }
    return NULL;
}

/*
 * Resolve the device of this mount, in this order:
 * 1. an explicit mount source that names a registered device;
 * 2. the device this mount point was bound to before;
 * 3. the newest registered littlefs device (the device table is head-inserted,
 *    so the caller that just registered its own device wins).
 * The resolved device is written back to the binding table, so a mount with an
 * explicit source also redirects later mount(NULL, ...) remounts of the same
 * path.
 * An explicit source that names no registered littlefs device resolves to NULL:
 * falling back to the binding table or to the newest device would mount another
 * disk without telling the caller (a typo would land on a different partition,
 * and the format-on-failure path in LfsMount would then wipe it). Only a NULL
 * source keeps the fallback chain.
 */
static struct DeviceDesc *LfsResolveDevice(const char *mpPath, const char *devName)
{
    struct DeviceDesc *device = NULL;

    if (devName != NULL) {
        device = LfsFindDeviceByName(devName);
        if (device == NULL) {
            return NULL;
        }
        LfsDevBindSet(mpPath, device);
        return device;
    }

    device = LfsDevBindFind(mpPath);
    if (device != NULL) {
        return device;
    }

    for (device = getDeviceList(); device != NULL; device = device->dNext) {
        if ((device->dFsType != NULL) && (strcmp(device->dFsType, "littlefs") == 0)) {
            break;
        }
    }
    LfsDevBindSet(mpPath, device);
    return device;
}

/* Address = partition base + block * blockSize + off. */
static int LfsBlockAddr(const struct LfsBlockCtx *ctx, const struct lfs_config *c,
                        lfs_block_t block, lfs_off_t off, UINT32 *addr)
{
    if ((ctx == NULL) || (ctx->device == NULL) || (ctx->device->dAddrArray == NULL)) {
        return -1;
    }
    if ((ctx->partNo < 0) || (ctx->partNo >= ctx->device->dPartNum)) {
        return -1;
    }

    *addr = (UINT32)((c->block_size * block) + off) +
            (UINT32)ctx->device->dAddrArray[ctx->partNo];
    return 0;
}

WEAK int littlefs_block_read(const struct lfs_config *c, lfs_block_t block,
                             lfs_off_t off, void *dst, lfs_size_t size)
{
    struct LfsBlockCtx *ctx = (struct LfsBlockCtx *)c->context;
    UINT32 addr = 0;

    if ((ctx == NULL) || (ctx->readFunc == NULL) || (LfsBlockAddr(ctx, c, block, off, &addr) != 0)) {
        return -1;
    }

    return ctx->readFunc(ctx->partNo, &addr, dst, size);
}

WEAK int littlefs_block_write(const struct lfs_config *c, lfs_block_t block,
                              lfs_off_t off, const void *dst, lfs_size_t size)
{
    struct LfsBlockCtx *ctx = (struct LfsBlockCtx *)c->context;
    UINT32 addr = 0;

    if ((ctx == NULL) || (ctx->writeFunc == NULL) || (LfsBlockAddr(ctx, c, block, off, &addr) != 0)) {
        return -1;
    }

    return ctx->writeFunc(ctx->partNo, &addr, dst, size);
}

WEAK int littlefs_block_erase(const struct lfs_config *c, lfs_block_t block)
{
    struct LfsBlockCtx *ctx = (struct LfsBlockCtx *)c->context;
    UINT32 addr = 0;

    if ((ctx == NULL) || (ctx->eraseFunc == NULL) || (LfsBlockAddr(ctx, c, block, 0, &addr) != 0)) {
        return -1;
    }

    return ctx->eraseFunc(ctx->partNo, addr, c->block_size);
}

WEAK int littlefs_block_sync(const struct lfs_config *c)
{
    (void)c;
    return 0;
}

static int ConvertFlagToLfsOpenFlag (int oflags)
{
    int lfsOpenFlag = 0;
    int accessMode = oflags & O_ACCMODE;

    if (oflags & O_CREAT) {
        lfsOpenFlag |= LFS_O_CREAT;
    }

    if (oflags & O_EXCL) {
        lfsOpenFlag |= LFS_O_EXCL;
    }

    if (oflags & O_TRUNC) {
        lfsOpenFlag |= LFS_O_TRUNC;
    }

    if (oflags & O_APPEND) {
        lfsOpenFlag |= LFS_O_APPEND;
    }

    if (accessMode == O_RDWR) {
        lfsOpenFlag |= LFS_O_RDWR;
    } else if (accessMode == O_WRONLY) {
        lfsOpenFlag |= LFS_O_WRONLY;
    } else {
        lfsOpenFlag |= LFS_O_RDONLY;
    }

    return lfsOpenFlag;
}

static int LittlefsErrno(int result)
{
    return (result < 0) ? -result : result;
}

/*
 * liteos_m's VfsMpFind passes the FULL path (pathInMp = path) to the FS
 * while littlefs expects a volume-relative name — without stripping,
 * open("/nboot/x") makes littlefs look for a "/nboot" directory inside the
 * volume (LFS_ERR_NOENT). Needed even in the single-device scenario because
 * the volumes are mounted at sub-paths (/nboot /nsystem /nuser).
 */
static const char *LfsStripMpPath(struct MountPoint *mp, const char *path)
{
    const char *mpPath = mp->mPath;
    const char *rel = path;

    if ((mpPath == NULL) || (rel == NULL)) {
        return path;
    }
    while ((*mpPath != '\0') && (*rel != '\0')) {
        if (*mpPath != *rel) {
            return path; /* prefix mismatch: keep full path */
        }
        ++mpPath;
        ++rel;
    }
    while (*rel == '/') {
        ++rel;
    }
    /*
     * littlefs root is "/" — an empty remainder (the mount point itself,
     * e.g. opendir("/user")) must map to "/" not ""
     */
    return (*rel == '\0') ? "/" : rel;
}

void LfsConfigAdapter(struct PartitionCfg *pCfg, const char *mpPath, const char *devName,
                      struct LfsBlockCtx *ctx, struct lfs_config *lfsCfg)
{
    if ((pCfg == NULL) || (ctx == NULL) || (lfsCfg == NULL)) {
        return;
    }

    /*
     * Bind device and block callbacks to this mount point; lfs_config.context
     * carries them so each mount keeps its own backend.
     */
    ctx->readFunc = pCfg->readFunc;
    ctx->writeFunc = pCfg->writeFunc;
    ctx->eraseFunc = pCfg->eraseFunc;
    ctx->partNo = pCfg->partNo;
    ctx->device = LfsResolveDevice(mpPath, devName);

    lfsCfg->context = (void *)ctx;

    lfsCfg->read_size = pCfg->readSize;
    lfsCfg->prog_size = pCfg->writeSize;
    lfsCfg->cache_size = pCfg->cacheSize;
    lfsCfg->block_cycles = pCfg->blockCycles;
    lfsCfg->lookahead_size = pCfg->lookaheadSize;
    lfsCfg->block_size = pCfg->blockSize;
    lfsCfg->block_count = pCfg->blockCount;

    lfsCfg->read = littlefs_block_read;
    lfsCfg->prog = littlefs_block_write;
    lfsCfg->erase = littlefs_block_erase;
    lfsCfg->sync = littlefs_block_sync;
}

int LfsMount(struct MountPoint *mp, unsigned long mountflags, const void *data)
{
    int ret;
    lfs_t *mountHdl = NULL;
    struct lfs_config *cfg = NULL;
    struct LfsBlockCtx *blockCtx = NULL;
    size_t allocSize = sizeof(lfs_t) + sizeof(struct lfs_config) + sizeof(struct LfsBlockCtx);

    if ((mp == NULL) || (mp->mPath == NULL) || (data == NULL)) {
        errno = EFAULT;
        ret = (int)LOS_NOK;
        goto errout;
    }

    if (mountflags & MS_REMOUNT) {
        errno = ENOSYS;
        ret = (int)LOS_NOK;
        goto errout;
    }

    /* Block context shares the lfs_t allocation and lives with the mount */
    mountHdl = (lfs_t *)LOSCFG_FS_MALLOC_HOOK(allocSize);
    if (mountHdl == NULL) {
        errno = ENODEV;
        ret = (int)LOS_NOK;
        goto errout;
    }
    (void)memset_s(mountHdl, allocSize, 0, allocSize);
    mp->mData = (void *)mountHdl;
    cfg = (void *)((UINTPTR)mountHdl + sizeof(lfs_t));
    blockCtx = (struct LfsBlockCtx *)((UINTPTR)cfg + sizeof(struct lfs_config));

    LfsConfigAdapter((struct PartitionCfg *)data, mp->mPath, mp->mDev, blockCtx, cfg);

    if ((mp->mDev != NULL) && (blockCtx->device == NULL)) {
        /* Explicit source names no registered device: report it instead of
         * mounting (and possibly formatting) a different disk */
        LOSCFG_FS_FREE_HOOK(mountHdl);
        mp->mData = NULL;
        errno = ENODEV;
        return (int)LOS_NOK;
    }

    ret = lfs_mount((lfs_t *)mp->mData, cfg);
    if (ret != 0) {
        ret = lfs_format((lfs_t *)mp->mData, cfg);
        if (ret == 0) {
            ret = lfs_mount((lfs_t *)mp->mData, cfg);
        }
    }
    if (ret != 0) {
        LOSCFG_FS_FREE_HOOK(mountHdl);
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }

errout:
    return ret;
}

int LfsUmount(struct MountPoint *mp)
{
    int ret;

    if (mp == NULL) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if (mp->mData == NULL) {
        errno = ENOENT;
        return (int)LOS_NOK;
    }

    ret = lfs_unmount((lfs_t *)mp->mData);
    if (ret != 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }

    LOSCFG_FS_FREE_HOOK(mp->mData);
    mp->mData = NULL;
    return ret;
}

int LfsUnlink(struct MountPoint *mp, const char *fileName)
{
    int ret;

    if ((mp == NULL) || (fileName == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if (mp->mData == NULL) {
        errno = ENOENT;
        return (int)LOS_NOK;
    }

    fileName = LfsStripMpPath(mp, fileName);
    ret = lfs_remove((lfs_t *)mp->mData, fileName);
    if (ret != 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }

    return ret;
}

int LfsMkdir(struct MountPoint *mp, const char *dirName)
{
    int ret;

    if ((dirName == NULL) || (mp == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if (mp->mData == NULL) {
        errno = ENOENT;
        return (int)LOS_NOK;
    }

    lfs_t *lfs = (lfs_t *)mp->mData;

    dirName = LfsStripMpPath(mp, dirName);
    ret = lfs_mkdir(lfs, dirName);
    if (ret != 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }

    return ret;
}

int LfsRmdir(struct MountPoint *mp, const char *dirName)
{
    int ret;
    lfs_t *lfs = NULL;

    if (mp == NULL) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if (mp->mData == NULL) {
        errno = ENOENT;
        return (int)LOS_NOK;
    }

    lfs = (lfs_t *)mp->mData;

    if (dirName == NULL) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    dirName = LfsStripMpPath(mp, dirName);
    ret = lfs_remove(lfs, dirName);
    if (ret != 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }

    return ret;
}

int LfsOpendir(struct Dir *dir, const char *dirName)
{
    int ret;

    if ((dir == NULL) || (dir->dMp == NULL) || (dir->dMp->mData == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    lfs_t *lfs = (lfs_t *)dir->dMp->mData;
    lfs_dir_t *dirInfo = (lfs_dir_t *)LOSCFG_FS_MALLOC_HOOK(sizeof(lfs_dir_t));
    if (dirInfo == NULL) {
        errno = ENOMEM;
        return (int)LOS_NOK;
    }

    (void)memset_s(dirInfo, sizeof(lfs_dir_t), 0, sizeof(lfs_dir_t));
    dirName = LfsStripMpPath(dir->dMp, dirName);
    ret = lfs_dir_open(lfs, dirInfo, dirName);
    if (ret != 0) {
        LOSCFG_FS_FREE_HOOK(dirInfo);
        errno = LittlefsErrno(ret);
        goto errout;
    }

    dir->dData = dirInfo;
    dir->dOffset = 0;

    return LOS_OK;

errout:
    return (int)LOS_NOK;
}

int LfsReaddir(struct Dir *dir, struct dirent *dent)
{
    int ret;
    struct lfs_info lfsInfo;

    if ((dir == NULL) || (dir->dMp == NULL) || (dir->dMp->mData == NULL) ||
        (dent == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if (dir->dData == NULL) {
        errno = EBADF;
        return (int)LOS_NOK;
    }

    lfs_t *lfs = (lfs_t *)dir->dMp->mData;
    lfs_dir_t *dirInfo = (lfs_dir_t *)dir->dData;

    ret = lfs_dir_read(lfs, dirInfo, &lfsInfo);
    if (ret == TRUE) {
        (void)strncpy_s(dent->d_name, sizeof(dent->d_name), lfsInfo.name, strlen(lfsInfo.name) + 1);
        if (lfsInfo.type == LFS_TYPE_DIR) {
            dent->d_type = DT_DIR;
        } else if (lfsInfo.type == LFS_TYPE_REG) {
            dent->d_type = DT_REG;
        }

        dent->d_reclen = lfsInfo.size;

        return LOS_OK;
    }

    if (ret != 0) {
        errno = LittlefsErrno(ret);
    }

    return (int)LOS_NOK;
}

int LfsClosedir(struct Dir *dir)
{
    int ret;

    if ((dir == NULL) || (dir->dMp == NULL) || (dir->dMp->mData == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if (dir->dData == NULL) {
        errno = EBADF;
        return (int)LOS_NOK;
    }

    lfs_t *lfs = (lfs_t *)dir->dMp->mData;
    lfs_dir_t *dirInfo = (lfs_dir_t *)dir->dData;

    ret = lfs_dir_close(lfs, dirInfo);
    if (ret != 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }

    LOSCFG_FS_FREE_HOOK(dirInfo);
    dir->dData = NULL;

    return ret;
}

int LfsOpen(struct File *file, const char *pathName, int openFlag)
{
    int ret;
    lfs_file_t *lfsHandle = NULL;

    if ((pathName == NULL) || (file == NULL) || (file->fMp == NULL) ||
        (file->fMp->mData == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    lfsHandle = (lfs_file_t *)LOSCFG_FS_MALLOC_HOOK(sizeof(lfs_file_t));
    if (lfsHandle == NULL) {
        errno = ENOMEM;
        return (int)LOS_NOK;
    }

    int lfsOpenFlag = ConvertFlagToLfsOpenFlag(openFlag);
    pathName = LfsStripMpPath(file->fMp, pathName);
    ret = lfs_file_open((lfs_t *)file->fMp->mData, lfsHandle, pathName, lfsOpenFlag);
    if (ret != 0) {
        LOSCFG_FS_FREE_HOOK(lfsHandle);
        errno = LittlefsErrno(ret);
        goto errout;
    }

    file->fData = (void *)lfsHandle;
    return ret;

errout:
    return INVALID_FD;
}

int LfsRead(struct File *file, char *buf, size_t len)
{
    int ret;
    struct MountPoint *mp = NULL;
    lfs_file_t *lfsHandle = NULL;

    if (buf == NULL) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if ((file == NULL) || (file->fData == NULL)) {
        errno = EBADF;
        return (int)LOS_NOK;
    }

    lfsHandle = (lfs_file_t *)file->fData;
    mp = file->fMp;
    if ((mp == NULL) || (mp->mData == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    ret = lfs_file_read((lfs_t *)mp->mData, lfsHandle, buf, len);
    if (ret < 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }
    return ret;
}

int LfsWrite(struct File *file, const char *buf, size_t len)
{
    int ret;
    struct MountPoint *mp = NULL;
    lfs_file_t *lfsHandle = NULL;

    if (buf == NULL) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if ((file == NULL) || (file->fData == NULL)) {
        errno = EBADF;
        return (int)LOS_NOK;
    }

    lfsHandle = (lfs_file_t *)file->fData;
    mp = file->fMp;
    if ((mp == NULL) || (mp->mData == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    ret = lfs_file_write((lfs_t *)mp->mData, lfsHandle, buf, len);
    if (ret < 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }
    return ret;
}

off_t LfsSeek(struct File *file, off_t offset, int whence)
{
    off_t ret;
    struct MountPoint *mp = NULL;
    lfs_file_t *lfsHandle = NULL;

    if ((file == NULL) || (file->fData == NULL)) {
        errno = EBADF;
        return (off_t)LOS_NOK;
    }

    lfsHandle = (lfs_file_t *)file->fData;
    mp = file->fMp;
    if ((mp == NULL) || (mp->mData == NULL)) {
        errno = EFAULT;
        return (off_t)LOS_NOK;
    }

    ret = (off_t)lfs_file_seek((lfs_t *)mp->mData, lfsHandle, offset, whence);
    if (ret < 0) {
        errno = LittlefsErrno(ret);
        ret = (off_t)LOS_NOK;
    }

    return ret;
}

int LfsClose(struct File *file)
{
    int ret;
    struct MountPoint *mp = NULL;
    lfs_file_t *lfsHandle = NULL;

    if ((file == NULL) || (file->fData == NULL)) {
        errno = EBADF;
        return (int)LOS_NOK;
    }

    lfsHandle = (lfs_file_t *)file->fData;
    mp = file->fMp;
    if ((mp == NULL) || (mp->mData == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    ret = lfs_file_close((lfs_t *)mp->mData, lfsHandle);
    if (ret != 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }

    LOSCFG_FS_FREE_HOOK(file->fData);
    file->fData = NULL;
    return ret;
}

int LfsRename(struct MountPoint *mp, const char *oldName, const char *newName)
{
    int ret;

    if ((mp == NULL) || (oldName == NULL) || (newName == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if (mp->mData == NULL) {
        errno = ENOENT;
        return (int)LOS_NOK;
    }

    ret = lfs_rename((lfs_t *)mp->mData, LfsStripMpPath(mp, oldName),
                     LfsStripMpPath(mp, newName));
    if (ret != 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }

    return ret;
}

int LfsStat(struct MountPoint *mp, const char *path, struct stat *buf)
{
    int ret;
    struct lfs_info info;

    if ((mp == NULL) || (path == NULL) || (buf == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    if (mp->mData == NULL) {
        errno = ENOENT;
        return (int)LOS_NOK;
    }

    ret = lfs_stat((lfs_t *)mp->mData, LfsStripMpPath(mp, path), &info);
    if (ret == 0) {
        buf->st_size = info.size;
        if (info.type == LFS_TYPE_REG) {
            buf->st_mode = S_IFREG;
        } else {
            buf->st_mode = S_IFDIR;
        }
    } else {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }

    return ret;
}

int LfsSync(struct File *file)
{
    int ret;
    struct MountPoint *mp = NULL;

    if ((file == NULL) || (file->fData == NULL)) {
        errno = EBADF;
        return (int)LOS_NOK;
    }

    if ((file->fMp == NULL) || (file->fMp->mData == NULL)) {
        errno = EFAULT;
        return (int)LOS_NOK;
    }

    mp = file->fMp;
    ret = lfs_file_sync((lfs_t *)mp->mData, (lfs_file_t *)file->fData);
    if (ret != 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }
    return ret;
}

int LfsFormat(const char *partName, void *privData)
{
    int ret;
    const char *devName = NULL;
    lfs_t lfs = {0};
    struct lfs_config cfg = {0};
    struct LfsBlockCtx blockCtx = {0};

    /*
     * partName is not a device name by contract: LOS_PartitionFormat() is also
     * called with a mount path (the VFS EBUSY check compares it with the mount
     * points). Use it only when it names a registered device, so formatting a
     * named device no longer silently targets the newest one; otherwise keep
     * the legacy "newest registered device" behaviour.
     */
    if (LfsFindDeviceByName(partName) != NULL) {
        devName = partName;
    }

    /* Format session uses a stack-local block context, no global state */
    LfsConfigAdapter((struct PartitionCfg *)privData, NULL, devName, &blockCtx, &cfg);

    if (blockCtx.device == NULL) {
        errno = ENODEV;
        return (int)LOS_NOK;
    }

    ret = lfs_format(&lfs, &cfg);
    if (ret != 0) {
        errno = LittlefsErrno(ret);
        ret = (int)LOS_NOK;
    }
    return ret;
}

static struct MountOps g_lfsMnt = {
    .mount = LfsMount,
    .umount = LfsUmount,
    .umount2 = NULL,
    .statfs = NULL,
};

static struct FileOps g_lfsFops = {
    .open = LfsOpen,
    .close = LfsClose,
    .read = LfsRead,
    .write = LfsWrite,
    .lseek = LfsSeek,
    .stat = LfsStat,
    .truncate = NULL,
    .unlink = LfsUnlink,
    .rename = LfsRename,
    .ioctl = NULL, /* not support */
    .sync = LfsSync,
    .rmdir = LfsRmdir,
    .opendir = LfsOpendir,
    .readdir = LfsReaddir,
    .closedir = LfsClosedir,
    .mkdir = LfsMkdir,
};

static struct FsManagement g_lfsMgt = {
    .fdisk = NULL,
    .format = LfsFormat,
};

void LfsInit(void)
{
    (void)OsFsRegister("littlefs", &g_lfsMnt, &g_lfsFops, &g_lfsMgt);
}
