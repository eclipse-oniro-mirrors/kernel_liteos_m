/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted under the following conditions:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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
 * CONTRIBUTORS BE LIABLE FOR ANY INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
 * GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT
 * OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <sys/types.h>
#include <sys/stat.h>
#include "los_typedef.h"
#include "los_box_pri.h"
#include "los_memory.h"
#include "los_fs.h"    /* fs prototypes: kernel calls use the bare POSIX names */

/* fs/vfs/vfs_fs.c 的 *_alias 实现入口由 los_fs.h 声明（LOSCFG_BOX 段） */

#define FS_BOX_PATH_MAX 256U
#define FS_BOX_BUF_MAX  512U

/* Copy a user path into kernel memory (los_queue_box.c copy pattern):
 * bound the length, probe the readable range, then copy. Returns NULL on
 * an empty, unreadable or overlong path. */
STATIC CHAR *FsBoxCopyPath(const CHAR *path)
{
    CHAR *copy;
    UINT32 len = OsStrlenFromUser(path, FS_BOX_PATH_MAX);

    /* OsStrlenFromUser returns 0 both for an empty string and for an
     * unreadable one; only the empty string reads back as '\0'. */
    if ((len >= FS_BOX_PATH_MAX) || ((len == 0U) && (path[0] != '\0'))) {
        return NULL;
    }
    if ((OsCheckValidDataAddr((UINTPTR)path, len + 1U) != LOS_OK) &&
        (OsCheckValidRodataAddr((UINTPTR)path, len + 1U) != LOS_OK)) {
        return NULL;
    }
    copy = (CHAR *)LOS_MemAlloc(m_aucSysMem0, len + 1U);
    if (copy == NULL) {
        return NULL;
    }
    if (OsCopyStringFromUser(copy, path, len + 1U) > len) {
        (VOID)LOS_MemFree(m_aucSysMem0, copy);
        return NULL;
    }
    return copy;
}

INT32 FsOpen(const char *path, INT32 flags, INT32 mode)
{
    CHAR *kpath;
    INT32 fd;

    if (path == NULL) {
        return -1;
    }
    kpath = FsBoxCopyPath(path);
    if (kpath == NULL) {
        return -1;
    }
    fd = (INT32)open_alias(kpath, flags, mode);
    (VOID)LOS_MemFree(m_aucSysMem0, kpath);
    return fd;
}

INT32 FsClose(INT32 fd)
{
    return (INT32)close_alias(fd);
}

INT32 FsRead(INT32 fd, void *buf, UINT32 nbyte)
{
    CHAR *kbuf;
    INT32 n;

    if (buf == NULL) {
        return -1;
    }
    if (nbyte == 0U) {
        return 0;
    }
    if (nbyte > FS_BOX_BUF_MAX) {
        nbyte = FS_BOX_BUF_MAX;     /* POSIX short read */
    }
    if (OsCheckValidDataAddr((UINTPTR)buf, nbyte) != LOS_OK) {
        return -1;
    }
    kbuf = (CHAR *)LOS_MemAlloc(m_aucSysMem0, nbyte);
    if (kbuf == NULL) {
        return -1;
    }
    n = (INT32)read_alias(fd, kbuf, nbyte);
    if (n > 0) {
        (VOID)OsCopyToUser(buf, kbuf, (UINT32)n);
    }
    (VOID)LOS_MemFree(m_aucSysMem0, kbuf);
    return n;
}

INT32 FsWrite(INT32 fd, const void *buf, UINT32 nbyte)
{
    CHAR *kbuf;
    INT32 n;

    if (buf == NULL) {
        return -1;
    }
    if (nbyte == 0U) {
        return 0;
    }
    if (nbyte > FS_BOX_BUF_MAX) {
        nbyte = FS_BOX_BUF_MAX;     /* caller loops for more, like a short write */
    }
    if (OsCheckValidDataAddr((UINTPTR)buf, nbyte) != LOS_OK) {
        return -1;
    }
    kbuf = (CHAR *)LOS_MemAlloc(m_aucSysMem0, nbyte);
    if (kbuf == NULL) {
        return -1;
    }
    if (OsCopyFromUser(kbuf, buf, nbyte) != LOS_OK) {
        (VOID)LOS_MemFree(m_aucSysMem0, kbuf);
        return -1;
    }
    n = (INT32)write_alias(fd, kbuf, nbyte);
    (VOID)LOS_MemFree(m_aucSysMem0, kbuf);
    return n;
}

INT32 FsLseek(INT32 fd, INT32 offset, INT32 whence)
{
    return (INT32)lseek_alias(fd, (off_t)offset, whence);
}

INT32 FsAccess(const char *path, INT32 mode)
{
    CHAR *kpath;
    INT32 ret;

    if (path == NULL) {
        return -1;
    }
    kpath = FsBoxCopyPath(path);
    if (kpath == NULL) {
        return -1;
    }
    ret = (INT32)access_alias(kpath, mode);
    (VOID)LOS_MemFree(m_aucSysMem0, kpath);
    return ret;
}

/* The usr world sees the file size only: full struct stat layout crossing
 * would need a shared header between the usr build and the kernel libc. */
INT32 FsStat(const char *path, INT32 *size)
{
    CHAR *kpath;
    struct stat kst;
    INT32 ret;

    if ((path == NULL) || (size == NULL)) {
        return -1;
    }
    kpath = FsBoxCopyPath(path);
    if (kpath == NULL) {
        return -1;
    }
    ret = (INT32)stat_alias(kpath, &kst);
    (VOID)LOS_MemFree(m_aucSysMem0, kpath);
    if (ret == 0) {
        INT32 ksize = (INT32)kst.st_size;
        if (OsCopyToUser(size, &ksize, sizeof(ksize)) != LOS_OK) {
            return -1;
        }
    }
    return ret;
}
