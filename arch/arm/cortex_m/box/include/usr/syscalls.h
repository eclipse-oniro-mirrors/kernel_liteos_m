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

#ifndef _USR_SYSCALLS_H
#define _USR_SYSCALLS_H

#include "los_typedef.h"
#include <sys/types.h>
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
#include "los_ld_elflib.h"
#endif

#undef LOS_TaskDelay
#undef LOS_PrintStr
#undef LOS_TaskUsrExit
#undef LOS_TaskPriGet
#undef LOS_TaskYield
#undef LOS_TaskLock
#undef LOS_TaskUnlock
#undef LOS_TaskDelete
#undef OsTaskDelete
#undef LOS_TaskResume
#undef LOS_TaskSuspend
#undef LOS_TaskPriSet
#undef OsTaskCreateOnlyDynamic
#undef OsTaskGetRecycleStack
#undef LOS_TaskCreateOnly
#undef LOS_TaskCreate
#undef LOS_TaskStackRecycle
#undef OsMuxCreate
#undef LOS_MuxDelete
#undef LOS_MuxPend
#undef LOS_MuxPost
#undef LOS_MuxHeld
#undef OsMuxSetAttr
#undef LOS_MuxCreate
#undef LOS_TaskCreateStatic
#undef LOS_TaskCreateOnlyStatic
#undef LOS_CurTaskPriSet
#undef LOS_TaskInfoGet
#undef LOS_TaskStatusGet
#undef LOS_SemCreate
#undef LOS_SemDelete
#undef LOS_SemPend
#undef LOS_SemPost
#undef LOS_SemGetValue
#undef UartPuts
#undef FsOpen
#undef FsClose
#undef FsRead
#undef FsWrite
#undef FsLseek
#undef FsAccess
#undef FsStat
#if defined(LOSCFG_FS_VFS)
extern int open(const char *path, int flags, ...);
extern int close(int fd);
extern int read(int fd, void *buf, unsigned int nbyte);
extern int write(int fd, const void *buf, unsigned int nbyte);
extern off_t lseek(int fd, off_t offset, int whence);
extern int access(const char *path, int mode);
extern int stat(const char *path, int *size);
#endif
#undef LOS_TaskEventRead
#undef LOS_TaskEventWrite
#undef LOS_SwtmrCreate
#undef LOS_SwtmrStart
#undef LOS_SwtmrStop
#undef LOS_SwtmrDelete
#undef LOS_SwtmrTimeGet
#undef LOS_SwtmrUsrInit
#undef OsSwtmrHandlerItemGet
#undef OsSwtmrUsrTaskInit
#undef LOS_CurrNanosec
#undef LOS_GetCpuCycle
#undef LOS_EventCreate
#undef LOS_EventDelete
#undef LOS_EventReadWithSId
#undef LOS_EventWriteWithSId
#undef LOS_EventPollWithSId
#undef LOS_EventClearWithSId
#undef LOS_EventWriteOnceWithSId
#undef LOS_QueueCreate
#undef LOS_QueueDelete
#undef LOS_QueueWriteCopy
#undef LOS_QueueReadCopy
#undef LOS_CurTaskIDGet
#undef LOS_TaskResRecycle
#undef LOS_TaskDetach
#undef LOS_TaskJoin
#undef LOS_BinarySemCreate
#undef LOS_QueueWriteHeadCopy
#undef LOS_QueueInfoGet
#undef LOS_QueueCreateStatic
#undef LOS_Msleep
#undef LOS_MDelay
#undef LOS_UDelay
#undef LOS_SysCycleGet
#undef LOS_CyclePerTickGet
#ifdef LOSCFG_BASE_IPC_CONDVAR
#undef OsCondVarCreate
#undef OsCondVarDelete
#undef OsCondVarSignal
#undef OsCondVarWait
#endif
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
#undef LOS_ModuleSizeGet
#undef LOS_MemLoadStatic
#undef LOS_FindSymByName
#undef LOS_ModuleUnload
#endif
#ifdef LOSCFG_BASE_IPC_SHMEM
#undef LOS_ShmCreate
#undef LOS_ShmGet
#undef LOS_ShmSetAccessFlag
#undef LOS_ShmAttach
#undef LOS_ShmDetach
#undef LOS_ShmDelete
#undef LOS_SIdGrant
#undef LOS_SIdDeGrant
#undef LOS_SIdCheckGranted
#undef LOS_SIdCheckBoxGranted
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#include "los_swtmr.h"
#include "los_task.h"
#ifdef LOSCFG_BASE_IPC_QUEUE
#include "los_queue.h"
#endif

#define LITEOS_SYSCALL_DEF(num, ret, name, ...)  ret name(__VA_ARGS__);
#include "../syscalls_def.h"

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _USR_SYSCALLS_H */
