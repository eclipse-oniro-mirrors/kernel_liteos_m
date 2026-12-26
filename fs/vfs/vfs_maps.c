/*
 * Copyright (c) 2022-2022 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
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

#include "vfs_maps.h"
#include "vfs_operations.h"
#include <stdlib.h>
#include "securec.h"
#include "los_debug.h"
#include "los_compiler.h"
#include "los_fs.h"

struct FsMap *g_fsMap = NULL;

struct FsMap *VfsFsMapGet(const char *fsType)
{
    struct FsMap *curr = g_fsMap;

    (void)LOS_FsLock();
    while (curr != NULL) {
        if ((curr->fsType != NULL) && (fsType != NULL) &&
            (strcmp(curr->fsType, fsType) == 0)) {
            LOS_FsUnlock();
            return curr;
        }
        curr = curr->next;
    }

    LOS_FsUnlock();
    return NULL;
}

int OsFsRegister(const char *fsType, const struct MountOps *fsMops,
                 const struct FileOps *fsFops, const struct FsManagement *fsMgt)
{
    size_t len;
    if ((fsMops == NULL) || (fsFops == NULL)) {
        VFS_ERRNO_SET(EINVAL);
        return (int)LOS_NOK;
    }

    struct FsMap *newfs = (struct FsMap *)LOSCFG_FS_MALLOC_HOOK(sizeof(struct FsMap));
    if (newfs == NULL) {
        PRINT_ERR("Fs register malloc failed, fsType %s.\n", fsType);
        VFS_ERRNO_SET(ENOMEM);
        return (int)LOS_NOK;
    }
    (void)memset_s(newfs, sizeof(struct FsMap), 0, sizeof(struct FsMap));

    len = strlen(fsType) + 1;
    newfs->fsType = LOSCFG_FS_MALLOC_HOOK(len);
    if (newfs->fsType == NULL) {
        LOSCFG_FS_FREE_HOOK(newfs);
        VFS_ERRNO_SET(ENOMEM);
        return (int)LOS_NOK;
    }
    (void)strcpy_s((char *)newfs->fsType, len, fsType);

    newfs->fsMops = fsMops;
    newfs->fsFops = fsFops;
    newfs->fsMgt = fsMgt;
    newfs->fsRefs = 0;

    (void)LOS_FsLock();
    newfs->next = g_fsMap;
    g_fsMap = newfs;

    LOS_FsUnlock();
    return LOS_OK;
}

int LOS_FsRegister(const char *fsType, const struct MountOps *fsMops,
                   const struct FileOps *fsFops, const struct FsManagement *fsMgt)
{
    if (VfsFsMapGet(fsType) != NULL) {
        PRINT_ERR("fsType has been registered or fsType error\n");
        VFS_ERRNO_SET(EINVAL);
        return (int)LOS_NOK;
    }

    return OsFsRegister(fsType, fsMops, fsFops, fsMgt);
}

/*
 * Remove a fsType from the vfs map and release what OsFsRegister() allocated
 * for it. The op tables themselves are owned by the caller (every in-tree fs
 * passes static tables), so only the FsMap node and its fsType copy go away.
 *
 * A fsType that still has mount points cannot be removed: unmounting it later
 * would call through a freed ops table. VfsMountPointInit()/umount() keep
 * fsRefs balanced, so fsRefs is exactly the number of live mount points.
 */
int OsFsUnregister(const char *fsType)
{
    struct FsMap *prev = NULL;
    struct FsMap *curr = NULL;

    if (fsType == NULL) {
        VFS_ERRNO_SET(EINVAL);
        return (int)LOS_NOK;
    }

    (void)LOS_FsLock();
    curr = g_fsMap;
    while (curr != NULL) {
        if ((curr->fsType != NULL) && (strcmp(curr->fsType, fsType) == 0)) {
            break;
        }
        prev = curr;
        curr = curr->next;
    }

    if (curr == NULL) {
        LOS_FsUnlock();
        VFS_ERRNO_SET(ENOENT);
        return (int)LOS_NOK;
    }

    if (curr->fsRefs != 0) {
        LOS_FsUnlock();
        VFS_ERRNO_SET(EBUSY);
        return (int)LOS_NOK;
    }

    if (prev == NULL) {
        g_fsMap = curr->next;
    } else {
        prev->next = curr->next;
    }
    LOS_FsUnlock();

    /* Unlinked under the lock, so no mount can pick it up again; the free is
     * done outside the critical section as OsFsRegister() does. */
    LOSCFG_FS_FREE_HOOK((void *)curr->fsType);
    LOSCFG_FS_FREE_HOOK(curr);
    return LOS_OK;
}

int LOS_FsUnregister(const char *fsType)
{
    return OsFsUnregister(fsType);
}
