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

#ifndef SYSCALLS_DEF_H
#define SYSCALLS_DEF_H

#if !defined(LITEOS_SYSCALL_DEF)
#error "define LITEOS_SYSCALL_DEF before including syscalls_def.h"
#endif

LITEOS_SYSCALL_DEF(2, UINT32, LOS_TaskDelay, UINT32 tick)

LITEOS_SYSCALL_DEF(130, UINT32, LOS_PrintStr, const CHAR *str)

LITEOS_SYSCALL_DEF(131, UINT32, LOS_OffsetTest,
                   UINT32 a1, UINT32 a2, UINT32 a3, UINT32 a4,
                   UINT32 a5, UINT32 a6, UINT32 a7, UINT32 a8)

LITEOS_SYSCALL_DEF(132, VOID, UartPuts,
                   const CHAR *s, UINT32 len, BOOL isLock)

LITEOS_SYSCALL_DEF(SYSCALL_NUM_TASK_USR_EXIT, UINT32, LOS_TaskUsrExit, UINT32 ret)

#ifdef LOSCFG_BOX
LITEOS_SYSCALL_DEF(1, UINT32, LOS_TaskCreateStatic,
                   UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *topStack)
#endif
LITEOS_SYSCALL_DEF(4, UINT16, LOS_TaskPriGet, UINT32 taskId)
LITEOS_SYSCALL_DEF(5, UINT32, LOS_CurTaskPriSet, UINT16 taskPrio)
LITEOS_SYSCALL_DEF(6, UINT32, LOS_TaskYield, VOID)
LITEOS_SYSCALL_DEF(7, VOID, LOS_TaskLock, VOID)
LITEOS_SYSCALL_DEF(8, VOID, LOS_TaskUnlock, VOID)
LITEOS_SYSCALL_DEF(9, UINT32, LOS_TaskInfoGet,
                   UINT32 taskId, TSK_INFO_S *taskInfo)
LITEOS_SYSCALL_DEF(10, UINT32, LOS_TaskStatusGet,
                   UINT32 taskId, UINT32 *taskStatus)
LITEOS_SYSCALL_DEF(11, UINT32, LOS_TaskDelete, UINT32 taskId)
LITEOS_SYSCALL_DEF(12, UINT32, LOS_TaskResume, UINT32 taskId)
LITEOS_SYSCALL_DEF(13, UINT32, LOS_TaskSuspend, UINT32 taskId)
LITEOS_SYSCALL_DEF(14, UINT32, LOS_TaskPriSet, UINT32 taskId, UINT16 taskPrio)
#ifdef LOSCFG_BOX
LITEOS_SYSCALL_DEF(15, UINT32, LOS_TaskCreateOnlyStatic,
                   UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *topStack)
#endif
LITEOS_SYSCALL_DEF(38, UINT32, OsTaskCreateOnlyDynamic,
                   UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *usrTopStack)
LITEOS_SYSCALL_DEF(39, VOID *, OsTaskGetRecycleStack, VOID)

LITEOS_SYSCALL_DEF(3, UINT32, LOS_CurTaskIDGet, VOID)
#ifdef LOSCFG_TASK_JOINABLE
LITEOS_SYSCALL_DEF(16, UINT32, LOS_TaskDetach, UINT32 taskId)
LITEOS_SYSCALL_DEF(17, UINT32, LOS_TaskJoin,
                   UINT32 taskId, UINTPTR *retval)
#endif
LITEOS_SYSCALL_DEF(18, VOID, LOS_TaskResRecycle, VOID)

#ifdef LOSCFG_BASE_IPC_MUX
LITEOS_SYSCALL_DEF(75, UINT32, OsMuxCreate, UINT32 *sId, UINT32 attr)
LITEOS_SYSCALL_DEF(76, UINT32, LOS_MuxDelete, UINT32 sId)
LITEOS_SYSCALL_DEF(77, UINT32, LOS_MuxPend, UINT32 sId, UINT32 timeout)
LITEOS_SYSCALL_DEF(78, UINT32, LOS_MuxPost, UINT32 sId)
LITEOS_SYSCALL_DEF(79, UINT32, LOS_MuxHeld, UINT32 sId)
#endif

#ifdef LOSCFG_BASE_IPC_SEM
LITEOS_SYSCALL_DEF(80, UINT32, LOS_SemCreate, UINT16 count, UINT32 *sId)
LITEOS_SYSCALL_DEF(81, UINT32, LOS_SemDelete, UINT32 sId)
LITEOS_SYSCALL_DEF(82, UINT32, LOS_SemPend, UINT32 sId, UINT32 timeout)
LITEOS_SYSCALL_DEF(83, UINT32, LOS_SemPost, UINT32 sId)
LITEOS_SYSCALL_DEF(84, UINT32, LOS_SemGetValue, UINT32 sId, INT32 *currVal)
LITEOS_SYSCALL_DEF(85, UINT32, LOS_BinarySemCreate,
                   UINT16 count, UINT32 *semHandle)
#endif

#ifdef LOSCFG_BASE_IPC_EVENT
LITEOS_SYSCALL_DEF(133, UINT32, LOS_TaskEventRead,
                   UINT32 event, UINT32 timeout)
LITEOS_SYSCALL_DEF(134, UINT32, LOS_TaskEventWrite,
                   UINT32 taskId, UINT32 event)
#endif

#ifdef LOSCFG_BASE_CORE_SWTMR
LITEOS_SYSCALL_DEF(135, UINT32, LOS_SwtmrCreate,
                   UINT32 interval, UINT8 mode, SWTMR_PROC_FUNC handler, UINT32 *swtmrID, UINTPTR arg)
LITEOS_SYSCALL_DEF(136, UINT32, LOS_SwtmrStart, UINT32 swtmrId)
LITEOS_SYSCALL_DEF(137, UINT32, LOS_SwtmrStop, UINT32 swtmrId)
LITEOS_SYSCALL_DEF(138, UINT32, LOS_SwtmrDelete, UINT32 swtmrId)
LITEOS_SYSCALL_DEF(139, UINT32, OsSwtmrHandlerItemGet,
                   SwtmrHandlerItem *item)
LITEOS_SYSCALL_DEF(140, UINT32, OsSwtmrUsrTaskInit,
                   UINT16 boxId, UINT32 stackSize)
LITEOS_SYSCALL_DEF(156, UINT32, LOS_SwtmrTimeGet,
                   UINT32 swtmrId, UINT32 *tick)
LITEOS_SYSCALL_DEF(157, UINT32, LOS_SwtmrUsrInit,
                   VOID *taskStack, UINT32 stackSize)
#endif

LITEOS_SYSCALL_DEF(20, UINT64, LOS_CurrNanosec, VOID)
LITEOS_SYSCALL_DEF(22, VOID, LOS_GetCpuCycle,
                   UINT32 *cntHi, UINT32 *cntLo)

#ifdef LOSCFG_BASE_IPC_EVENT
LITEOS_SYSCALL_DEF(141, UINT32, LOS_EventCreate, UINT32 *sId)
LITEOS_SYSCALL_DEF(142, UINT32, LOS_EventDelete, UINT32 sId)
LITEOS_SYSCALL_DEF(143, UINT32, LOS_EventReadWithSId,
                   UINT32 sId, UINT32 eventMask, UINT32 mode, UINT32 timeout)
LITEOS_SYSCALL_DEF(144, UINT32, LOS_EventWriteWithSId,
                   UINT32 sId, UINT32 events)
LITEOS_SYSCALL_DEF(145, UINT32, LOS_EventPollWithSId,
                   UINT32 sId, UINT32 eventMask, UINT32 mode)
LITEOS_SYSCALL_DEF(146, UINT32, LOS_EventClearWithSId,
                   UINT32 sId, UINT32 events)
LITEOS_SYSCALL_DEF(151, UINT32, LOS_EventWriteOnceWithSId,
                   UINT32 sId, UINT32 events)
#endif

#ifdef LOSCFG_BASE_IPC_QUEUE
LITEOS_SYSCALL_DEF(147, UINT32, LOS_QueueCreate,
                   const CHAR *queueName, UINT16 len, UINT32 *queueID, UINT32 flags,
                   UINT16 maxMsgSize)
LITEOS_SYSCALL_DEF(148, UINT32, LOS_QueueDelete, UINT32 queueID)
LITEOS_SYSCALL_DEF(149, UINT32, LOS_QueueWriteCopy,
                   UINT32 queueID, VOID *bufferAddr, UINT32 bufferSize, UINT32 timeOut)
LITEOS_SYSCALL_DEF(150, UINT32, LOS_QueueReadCopy,
                   UINT32 queueID, VOID *bufferAddr, UINT32 *bufferSize, UINT32 timeOut)
LITEOS_SYSCALL_DEF(88, UINT32, LOS_QueueWriteHeadCopy,
                   UINT32 queueID, VOID *bufferAddr, UINT32 bufferSize, UINT32 timeOut)
LITEOS_SYSCALL_DEF(87, UINT32, LOS_QueueInfoGet,
                   UINT32 queueID, QUEUE_INFO_S *queueInfo)
#if (LOSCFG_QUEUE_STATIC_ALLOCATION == 1)
LITEOS_SYSCALL_DEF(86, UINT32, LOS_QueueCreateStatic,
                   const CHAR *queueName, UINT16 len, UINT32 *queueID, UINT32 flags,
                   UINT16 maxMsgSize, VOID *queueMem, UINT16 memSize)
#endif
#endif

#ifdef LOSCFG_BASE_IPC_CONDVAR
LITEOS_SYSCALL_DEF(152, UINT32, OsCondVarCreate, UINT32 *sId)
LITEOS_SYSCALL_DEF(153, UINT32, OsCondVarDelete, UINT32 sId)
LITEOS_SYSCALL_DEF(154, UINT32, OsCondVarSignal, UINT32 sId, BOOL isBroadcast)
LITEOS_SYSCALL_DEF(155, UINT32, OsCondVarWait,
                   UINT32 sId, UINT32 mutexId, UINT32 absTicks)
#endif

LITEOS_SYSCALL_DEF(158, VOID, LOS_Msleep, UINT32 mSecs)
LITEOS_SYSCALL_DEF(159, VOID, LOS_MDelay, UINT32 mSecs)
LITEOS_SYSCALL_DEF(160, VOID, LOS_UDelay, UINT64 uSecs)
LITEOS_SYSCALL_DEF(161, UINT64, LOS_SysCycleGet, VOID)
LITEOS_SYSCALL_DEF(162, UINT32, LOS_CyclePerTickGet, VOID)

#endif
