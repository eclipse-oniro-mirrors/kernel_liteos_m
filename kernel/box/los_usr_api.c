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

#include "los_typedef.h"
#include "los_task.h"
#include "los_tick.h"
#include "los_memory.h"
#include "los_box_pri.h"
#include "los_mux_pri.h"
#include "los_tick.h"
#include "los_memory.h"
#include "los_box_pri.h"
#include "syscalls.h"
#include <stdarg.h>

/* [0] is the current box's pool */
extern UINTPTR g_boxLocalPool[];


LITE_OS_SEC_TEXT_USRSPACE __attribute__((noinline, used))
UINT32 LOS_MS2Tick(UINT32 millisec)
{
    UINT64 delayTick;

    if (millisec == UINT32_MAX) {
        return UINT32_MAX;
    }

    delayTick = (((UINT64)millisec * LOSCFG_BASE_CORE_TICK_PER_SECOND) +
                 OS_SYS_MS_PER_SECOND - 1U) / OS_SYS_MS_PER_SECOND;
    if (delayTick > UINT32_MAX) {
        return UINT32_MAX;
    }
    return (UINT32)delayTick;
}

LITE_OS_SEC_TEXT_USRSPACE
UINT32 LOS_Tick2MS(UINT32 tick)
{
    UINT64 delayMs = ((UINT64)tick * OS_SYS_MS_PER_SECOND) / LOSCFG_BASE_CORE_TICK_PER_SECOND;
    if (delayMs > UINT32_MAX) {
        return UINT32_MAX;
    }
    return (UINT32)delayMs;
}

LITE_OS_SEC_TEXT_USRSPACE
UINT64 LOS_TickCountGet(VOID)
{
    return OsUsrTickCountGet();
}

LITE_OS_SEC_TEXT_USRSPACE
UINT32 LOS_MuxCreate(UINT32 *sId)
{
    return OsMuxCreate(sId, (UINT32)OS_MUX_PROT_PRIO_INHERIT | OS_MUX_TYPE_RECURSIVE);
}

LITE_OS_SEC_TEXT_USRSPACE
UINT32 LOS_TaskCreateOnly(UINT32 *taskId, TSK_INIT_PARAM_S *initParam)
{
    VOID *stack;
    UINTPTR pool;
    UINT32 stackSize;
    UINT32 ret;

    if ((taskId == NULL) || (initParam == NULL)) {
        return LOS_ERRNO_TSK_PTR_NULL;
    }

    if (OS_IN_KER_STATE) {
        return OsTaskCreateOnly(taskId, initParam, NULL, FALSE, NULL);
    } else {
        pool = g_boxLocalPool[0];
    }
    
    stackSize = ALIGN(initParam->uwStackSize, LOSCFG_STACK_POINT_ALIGN_SIZE);
    stack = LOS_MemAllocAlign((VOID *)pool, stackSize,
                              LOSCFG_STACK_POINT_ALIGN_SIZE);
    if (stack == NULL) {
        return LOS_ERRNO_TSK_NO_MEMORY;
    }
    ret = OsTaskCreateOnlyDynamic(taskId, initParam, stack);
    if (ret != LOS_OK) {
        (VOID)LOS_MemFree((VOID *)pool, stack);
        return ret;
    }
    return LOS_OK;
}

LITE_OS_SEC_TEXT_USRSPACE
UINT32 LOS_TaskCreate(UINT32 *taskId, TSK_INIT_PARAM_S *initParam)
{
    UINT32 ret = LOS_TaskCreateOnly(taskId, initParam);

    if (ret != LOS_OK) {
        return ret;
    }
    return LOS_TaskResume(*taskId);
}

LITE_OS_SEC_TEXT_USRSPACE
VOID LOS_TaskStackRecycle(VOID)
{
    VOID *stack;
    UINTPTR pool = g_boxLocalPool[0];

    while ((stack = OsTaskGetRecycleStack()) != NULL) {
        (VOID)LOS_MemFree((VOID *)pool, stack);
    }
}

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_BOX)
struct stat;  /* pointer-only fwd for the stat path */

extern int open_alias(const char *, int, ...);
extern int close_alias(int);
extern int read_alias(int, void *, unsigned int);
extern int write_alias(int, const void *, unsigned int);
#include <sys/types.h>
/* off_t is 64-bit (musl bits/alltypes.h). With the int-typed prototype the
 * compiler treats the whence argument register as a free scratch for the
 * g_curBoxId load, and the tail call below hands littlefs an invalid
 * whence (255); lfs_file_seek_ has no error branch for it, keeps
 * npos = file->pos and returns the unchanged offset, so every kernel-world
 * lseek degenerates into a no-op (ItLosFs002: lseek(128, SEEK_SET) -> 0 on
 * riscv, where whence lives in a3). Match the real vfs_fs.c prototype so
 * the argument registers are placed the same way FsLseek places them. */
extern off_t lseek_alias(int, off_t, int);
extern int access_alias(const char *, int);
extern int stat_alias(const char *, void *);

LITE_OS_SEC_TEXT_USRSPACE
int open(const char *path, int flags, ...)
{
    int mode = 0;
    va_list ap;
    va_start(ap, flags);
    if ((flags & 0100) != 0) {          /* O_CREAT (no fcntl.h on this path) */
        mode = va_arg(ap, int);
    }
    va_end(ap);
    if (g_curBoxId == OS_KERNEL_BOX) {
        return open_alias(path, flags, mode);
    }
    return FsOpen(path, flags, mode);
}

LITE_OS_SEC_TEXT_USRSPACE
int close(int fd)
{
    if (g_curBoxId == OS_KERNEL_BOX) {
        return close_alias(fd);
    }
    return FsClose(fd);
}

LITE_OS_SEC_TEXT_USRSPACE
int read(int fd, void *buf, unsigned int nbyte)
{
    if (g_curBoxId == OS_KERNEL_BOX) {
        return (int)read_alias(fd, buf, nbyte);
    }
    return FsRead(fd, buf, nbyte);
}

LITE_OS_SEC_TEXT_USRSPACE
int write(int fd, const void *buf, unsigned int nbyte)
{
    if (g_curBoxId == OS_KERNEL_BOX) {
        return (int)write_alias(fd, buf, nbyte);
    }
    return FsWrite(fd, buf, nbyte);
}

LITE_OS_SEC_TEXT_USRSPACE
off_t lseek(int fd, off_t offset, int whence)
{
    if (g_curBoxId == OS_KERNEL_BOX) {
        return lseek_alias(fd, offset, whence);
    }
    return (off_t)FsLseek(fd, (INT32)offset, whence);
}

LITE_OS_SEC_TEXT_USRSPACE
int access(const char *path, int mode)
{
    if (g_curBoxId == OS_KERNEL_BOX) {
        return access_alias(path, mode);
    }
    return FsAccess(path, mode);
}

LITE_OS_SEC_TEXT_USRSPACE
int stat(const char *path, int *size)
{
    if (g_curBoxId == OS_KERNEL_BOX) {
        return stat_alias(path, size);
    }
    return FsStat(path, size);
}
#endif /* FS_VFS && BOX */


