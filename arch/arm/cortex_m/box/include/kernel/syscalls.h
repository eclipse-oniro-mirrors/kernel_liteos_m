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

#ifndef _SYSCALL_H
#define _SYSCALL_H

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
#include "los_ld_elflib.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifdef LOS_DYN_SYSCALL_LIB
#define PREFIX DYNSYSCALL
#else
#define PREFIX(f) SYS_##f
#endif

#define LOS_TaskDelay                 PREFIX(LOS_TaskDelay)
#define LOS_PrintStr                  PREFIX(LOS_PrintStr)
#define LOS_TaskUsrExit               PREFIX(LOS_TaskUsrExit)

/* user-world file syscalls (kernel/box/los_fs_box.c) */
#if defined(LOSCFG_FS_VFS)
#define FsOpen                       PREFIX(FsOpen)
#define FsClose                      PREFIX(FsClose)
#define FsRead                       PREFIX(FsRead)
#define FsWrite                      PREFIX(FsWrite)
#define FsLseek                      PREFIX(FsLseek)
#define FsAccess                     PREFIX(FsAccess)
#define FsStat                       PREFIX(FsStat)
#endif
#define LOS_OffsetTest                PREFIX(LOS_OffsetTest)
#define UartPuts                      PREFIX(UartPuts)

#define LOS_TaskPriGet                PREFIX(LOS_TaskPriGet)
#define LOS_TaskYield                 PREFIX(LOS_TaskYield)
#define LOS_TaskLock                  PREFIX(LOS_TaskLock)
#define LOS_TaskUnlock                PREFIX(LOS_TaskUnlock)
#define LOS_TaskDelete                PREFIX(LOS_TaskDelete)
#define LOS_TaskResume                PREFIX(LOS_TaskResume)
#define LOS_TaskSuspend               PREFIX(LOS_TaskSuspend)
#define LOS_TaskPriSet                PREFIX(LOS_TaskPriSet)
#define OsTaskCreateOnlyDynamic       PREFIX(OsTaskCreateOnlyDynamic)
#define OsTaskGetRecycleStack         PREFIX(OsTaskGetRecycleStack)
#define LOS_TaskCreateOnly            PREFIX(LOS_TaskCreateOnly)
#define LOS_TaskCreate                PREFIX(LOS_TaskCreate)
#define LOS_TaskStackRecycle          PREFIX(LOS_TaskStackRecycle)
#define LOS_TaskCreateStatic          PREFIX(LOS_TaskCreateStatic)
#define LOS_TaskCreateOnlyStatic      PREFIX(LOS_TaskCreateOnlyStatic)
#define LOS_CurTaskPriSet             PREFIX(LOS_CurTaskPriSet)
#define LOS_TaskInfoGet               PREFIX(LOS_TaskInfoGet)
#define LOS_TaskStatusGet             PREFIX(LOS_TaskStatusGet)
#define LOS_CurTaskIDGet              PREFIX(LOS_CurTaskIDGet)
#define LOS_TaskResRecycle            PREFIX(LOS_TaskResRecycle)
#define OsTaskDelete                  PREFIX(OsTaskDelete)
#ifdef LOSCFG_TASK_JOINABLE
#define LOS_TaskDetach                PREFIX(LOS_TaskDetach)
#define LOS_TaskJoin                  PREFIX(LOS_TaskJoin)
#endif
#ifdef LOSCFG_BASE_IPC_EVENT
#define LOS_TaskEventRead             PREFIX(LOS_TaskEventRead)
#define LOS_TaskEventWrite            PREFIX(LOS_TaskEventWrite)
#endif
#ifdef LOSCFG_BASE_CORE_SWTMR
#define LOS_SwtmrCreate               PREFIX(LOS_SwtmrCreate)
#define LOS_SwtmrStart                PREFIX(LOS_SwtmrStart)
#define LOS_SwtmrStop                 PREFIX(LOS_SwtmrStop)
#define LOS_SwtmrDelete               PREFIX(LOS_SwtmrDelete)
#define LOS_SwtmrTimeGet              PREFIX(LOS_SwtmrTimeGet)
#define OsSwtmrHandlerItemGet         PREFIX(OsSwtmrHandlerItemGet)
#define OsSwtmrUsrTaskInit            PREFIX(OsSwtmrUsrTaskInit)
#define LOS_SwtmrUsrInit              PREFIX(LOS_SwtmrUsrInit)
#endif
#define LOS_CurrNanosec               PREFIX(LOS_CurrNanosec)
#define LOS_GetCpuCycle               PREFIX(LOS_GetCpuCycle)
#define LOS_MS2Tick                   PREFIX(LOS_MS2Tick)
#define LOS_Tick2MS                   PREFIX(LOS_Tick2MS)
#define LOS_TickCountGet              PREFIX(LOS_TickCountGet)
extern UINT64 LOS_CurrNanosec(VOID);
extern VOID LOS_GetCpuCycle(UINT32 *highCnt, UINT32 *lowCnt);
extern UINT32 LOS_MS2Tick(UINT32 millisec);
extern UINT32 LOS_Tick2MS(UINT32 tick);
extern UINT64 LOS_TickCountGet(VOID);

#define LOS_Msleep                     PREFIX(LOS_Msleep)
#define LOS_MDelay                     PREFIX(LOS_MDelay)
#define LOS_UDelay                     PREFIX(LOS_UDelay)
#define LOS_SysCycleGet                PREFIX(LOS_SysCycleGet)
#define LOS_CyclePerTickGet            PREFIX(LOS_CyclePerTickGet)
extern VOID LOS_MDelay(UINT32 millisec);
extern VOID LOS_UDelay(UINT64 microseconds);
extern UINT64 LOS_SysCycleGet(VOID);
extern UINT32 LOS_CyclePerTickGet(VOID);
#ifdef LOSCFG_BASE_IPC_EVENT
#define LOS_EventCreate               PREFIX(LOS_EventCreate)
#define LOS_EventDelete               PREFIX(LOS_EventDelete)
#define LOS_EventReadWithSId          PREFIX(LOS_EventReadWithSId)
#define LOS_EventWriteWithSId         PREFIX(LOS_EventWriteWithSId)
#define LOS_EventPollWithSId          PREFIX(LOS_EventPollWithSId)
#define LOS_EventClearWithSId         PREFIX(LOS_EventClearWithSId)
#define LOS_EventWriteOnceWithSId     PREFIX(LOS_EventWriteOnceWithSId)
#endif
#ifdef LOSCFG_BASE_IPC_QUEUE
#define LOS_QueueCreate               PREFIX(LOS_QueueCreate)
#define LOS_QueueDelete               PREFIX(LOS_QueueDelete)
#define LOS_QueueWriteCopy            PREFIX(LOS_QueueWriteCopy)
#define LOS_QueueReadCopy             PREFIX(LOS_QueueReadCopy)
#define LOS_QueueWriteHeadCopy       PREFIX(LOS_QueueWriteHeadCopy)
#define LOS_QueueInfoGet              PREFIX(LOS_QueueInfoGet)
#if (LOSCFG_QUEUE_STATIC_ALLOCATION == 1)
#define LOS_QueueCreateStatic         PREFIX(LOS_QueueCreateStatic)
#endif
#endif

#ifdef LOSCFG_BASE_IPC_MUX
#define OsMuxCreate                   PREFIX(OsMuxCreate)
#define LOS_MuxDelete                 PREFIX(LOS_MuxDelete)
#define LOS_MuxPend                   PREFIX(LOS_MuxPend)
#define LOS_MuxPost                   PREFIX(LOS_MuxPost)
#define LOS_MuxHeld                   PREFIX(LOS_MuxHeld)
#define OsMuxSetAttr                  PREFIX(OsMuxSetAttr)
#define LOS_MuxCreate                 PREFIX(LOS_MuxCreate)
#endif

#ifdef LOSCFG_BASE_IPC_SEM
#define LOS_SemCreate                PREFIX(LOS_SemCreate)
#define LOS_SemDelete                PREFIX(LOS_SemDelete)
#define LOS_SemPend                   PREFIX(LOS_SemPend)
#define LOS_SemPost                   PREFIX(LOS_SemPost)
#define LOS_SemGetValue               PREFIX(LOS_SemGetValue)
#define LOS_BinarySemCreate           PREFIX(LOS_BinarySemCreate)
#endif

#ifdef LOSCFG_BASE_IPC_CONDVAR
#define OsCondVarCreate               PREFIX(OsCondVarCreate)
#define OsCondVarDelete               PREFIX(OsCondVarDelete)
#define OsCondVarSignal               PREFIX(OsCondVarSignal)
#define OsCondVarWait                 PREFIX(OsCondVarWait)
extern UINT32 OsCondVarCreate(UINT32 *sId);
extern UINT32 OsCondVarDelete(UINT32 sId);
extern UINT32 OsCondVarSignal(UINT32 sId, BOOL isBroadcast);
extern UINT32 OsCondVarWait(UINT32 sId, UINT32 mutexId, UINT32 absTicks);
#endif

#ifdef LOSCFG_KERNEL_DYNLOAD
#define LOS_ModuleSizeGet             PREFIX(LOS_ModuleSizeGet)
#define LOS_MemLoadStatic             PREFIX(LOS_MemLoadStatic)
#define LOS_FindSymByName             PREFIX(LOS_FindSymByName)
#define LOS_ModuleUnload              PREFIX(LOS_ModuleUnload)
extern UINT32 LOS_ModuleSizeGet(const VOID *elfFileBuf, UINT32 bufLen, LD_MEM_CFG_S *cfg);
extern VOID *LOS_MemLoadStatic(const CHAR *elfFileName, UINT32 fileNameLen,
                               const VOID *elfFileBuf, UINT32 bufLen, const LD_MEM_CFG_S *cfg);
extern VOID *LOS_FindSymByName(VOID *handle, CHAR *name);
extern INT32 LOS_ModuleUnload(VOID *handle);
#endif

#ifdef LOSCFG_BASE_IPC_SHMEM
#define LOS_ShmCreate                PREFIX(LOS_ShmCreate)
#define LOS_ShmGet                   PREFIX(LOS_ShmGet)
#define LOS_ShmSetAccessFlag         PREFIX(LOS_ShmSetAccessFlag)
#define LOS_ShmAttach                PREFIX(LOS_ShmAttach)
#define LOS_ShmDetach                PREFIX(LOS_ShmDetach)
#define LOS_ShmDelete                PREFIX(LOS_ShmDelete)
#define LOS_SIdGrant                 PREFIX(LOS_SIdGrant)
#define LOS_SIdDeGrant               PREFIX(LOS_SIdDeGrant)
#define LOS_SIdCheckGranted          PREFIX(LOS_SIdCheckGranted)
#define LOS_SIdCheckBoxGranted       PREFIX(LOS_SIdCheckBoxGranted)
extern VOID *LOS_ShmCreate(UINT32 *sId, UINT32 *shmSize);
extern VOID *LOS_ShmGet(UINT32 sId, UINT32 *shmSize);
extern UINT32 LOS_ShmSetAccessFlag(UINT32 sId, UINT32 accessFlag);
extern UINT32 LOS_ShmAttach(UINT32 sId);
extern UINT32 LOS_ShmDetach(VOID);
extern UINT32 LOS_ShmDelete(UINT32 sId);
extern UINT32 LOS_SIdGrant(UINT32 sId, UINT32 boxId);
extern UINT32 LOS_SIdDeGrant(UINT32 sId, UINT32 boxId);
extern UINT32 LOS_SIdCheckGranted(UINT32 sId);
extern UINT32 LOS_SIdCheckBoxGranted(UINT32 sId, UINT32 boxId);
#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _SYSCALL_H */
