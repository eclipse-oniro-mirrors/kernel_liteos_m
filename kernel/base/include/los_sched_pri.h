/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#ifndef _LOS_SCHED_PRI_H
#define _LOS_SCHED_PRI_H

#include "los_sched.h"
#include "los_task_base.h"
#include "los_percpu_pri.h"
#include "los_interrupt.h"
#include "los_context.h"
#include "los_priqueue_pri.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

#define OS_SCHED_MINI_PERIOD       (g_sysClock / LOSCFG_BASE_CORE_TICK_PER_SECOND_MINI)
#define OS_SCHED_MAX_RESPONSE_TIME OS_SORT_LINK_UINT64_MAX

extern UINT32 g_taskScheduled;
/*
 * Schedule flag, one bit represents one core.
 * This flag is used to prevent kernel scheduling before OSStartToRun.
 */
#define OS_SCHEDULER_SET(cpuid) do {     \
    g_taskScheduled |= (1U << (cpuid));  \
} while (0)

#define OS_SCHEDULER_CLR(cpuid) do {     \
    g_taskScheduled &= ~(1U << (cpuid)); \
} while (0)

#define OS_SCHEDULER_ACTIVE ((g_taskScheduled & (1U << ArchCurrCpuid())) != 0)

#define OS_SCHEDULER_ALL_ACTIVE (g_taskScheduled == LOSCFG_KERNEL_CPU_MASK)
typedef BOOL (*SchedScan)(VOID);

typedef enum {
    INT_NO_RESCH = 0,
    INT_PEND_RESCH,
    INT_SUSPEND_DELETE_RESCH,
} SchedFlag;

#ifndef LOSCFG_SCHED_LATENCY
extern VOID OsSchedProcSchedFlag(VOID);

STATIC INLINE VOID OsSetSchedFlag(UINT32 schedFlag)
{
    OsPercpuGet()->schedFlag = schedFlag;
}
#else
STATIC INLINE VOID OsSchedProcSchedFlag(VOID)
{
}
STATIC INLINE VOID OsSetSchedFlag(UINT32 schedFlag)
{
    (VOID)schedFlag;
}
#endif

/* Check if preemptible with counter flag */
STATIC INLINE BOOL OsPreemptable(VOID)
{
    /*
     * Unlike OsPreemptableInSched, the int may be not disabled when OsPreemptable
     * is called, needs manually disable interrupt, to prevent current task from
     * being migrated to another core, and get the wrong preemptible status.
     */
    UINT32 intSave = LOS_IntLock();
    BOOL preemptible = (OsPercpuGet()->taskLockCnt == 0);
    if (!preemptible) {
        OsSetSchedFlag(INT_PEND_RESCH);
    }

    LOS_IntRestore(intSave);
    return preemptible;
}

LITE_OS_SEC_ALW_INLINE STATIC INLINE BOOL OsPreemptableInSched(VOID)
{
    BOOL preemptible = FALSE;

#ifdef LOSCFG_KERNEL_SMP
    /*
     * For smp systems, schedule must hold the task spinlock, and this counter
     * will increase by 1 in that case.
     */
    preemptible = (OsPercpuGet()->taskLockCnt == 1);
#else
    preemptible = (OsPercpuGet()->taskLockCnt == 0);
#endif
    if (!preemptible) {
        OsSetSchedFlag(INT_PEND_RESCH);
    }

    return preemptible;
}

STATIC INLINE UINT64 OsGetCurrSchedTimeCycle(VOID)
{
    return LOS_SysCycleGet();
}

STATIC INLINE BOOL OsCheckKernelRunning(VOID)
{
    return OS_SCHEDULER_ACTIVE;
}

VOID OsSchedResetSchedResponseTime(UINT64 responseTime);

VOID OsSchedSetIdleTaskSchedParam(LosTaskCB *idleTask);

UINT32 OsSchedSwtmrScanRegister(SchedScan func);

VOID OsSchedUpdateExpireTime(VOID);

UINT64 OsSchedGetNextExpireTime(UINT64 startTime);

#if defined(LOSCFG_KERNEL_TICKLESS_GLOBAL)
VOID OsSchedExpireTimeUpdate(LosTaskCB *newTask, LosTaskCB *runTask);

VOID OsSchedExpireTimeUpdateTimed(LosTaskCB *newTask, LosTaskCB *runTask, UINT64 currTime);

#else
STATIC INLINE VOID OsSchedExpireTimeUpdate(LosTaskCB *newTask, LosTaskCB *runTask)
{
    (void)newTask;
    (void)runTask;
}

STATIC INLINE VOID OsSchedExpireTimeUpdateTimed(LosTaskCB *newTask, LosTaskCB *runTask, UINT64 currTime)
{
    (void)newTask;
    (void)runTask;
    (void)currTime;
}
#endif

VOID SchedTimeBaseInit(VOID);

#ifdef LOSCFG_KERNEL_SMP
STATIC INLINE VOID OsSchedAffiChange(VOID *task)
{
    (VOID)task;
}
#endif

VOID OsSchedFreezeTask(LosTaskCB *taskCB);

VOID OsSchedUnfreezeTask(LosTaskCB *taskCB);

extern INT32 g_schedTimeSlice;
extern INT32 g_schedTimeSliceMin;

/*
 * Returns TRUE when the task still holds time slice (queue at head);
 * FALSE when exhausted - the slice is recharged (queue at tail).
 */
STATIC INLINE BOOL OsSchedTimeSliceReset(LosTaskCB *taskCB)
{
    if (taskCB->timeSlice > g_schedTimeSliceMin) {
        return TRUE;
    }
    taskCB->timeSlice = g_schedTimeSlice;
    return FALSE;
}

#if defined(LOSCFG_KERNEL_TICKLESS_GLOBAL) || defined(LOSCFG_KERNEL_TICK_PERIODIC_TIMESLICE_REDUCE)
STATIC INLINE VOID OsTimeSliceUpdate(LosTaskCB *taskCB, UINT64 currTime)
{
    LOS_ASSERT(currTime >= taskCB->startTime);

    INT32 incTime = currTime - taskCB->startTime;
    if (taskCB->taskId != OsPercpuGet()->idleTaskId) {
        taskCB->timeSlice -= incTime;
    }
    taskCB->startTime = currTime;
}
#else
STATIC INLINE VOID OsTimeSliceUpdate(LosTaskCB *taskCB, UINT64 currTime)
{
    (VOID)currTime;
    if (taskCB->taskId != OsPercpuGet()->idleTaskId) {
        taskCB->timeSlice -= OS_CYCLE_PER_TICK;
    }
}
#endif

VOID OsSchedTaskDeQueue(LosTaskCB *taskCB);

STATIC INLINE BOOL OsSchedReadyTaskRemove(LosTaskCB *taskCB)
{
    OsSchedTaskDeQueue(taskCB);
    return TRUE;
}

VOID OsSchedTaskEnQueue(LosTaskCB *taskCB);


VOID OsSchedWait(LosTaskCB *runTask, LOS_DL_LIST *list, UINT32 timeout);

VOID OsSchedWake(LosTaskCB *resumedTask);

BOOL OsSchedPrioModify(LosTaskCB *taskCB, UINT16 priority);


STATIC INLINE UINT32 OsSchedYield(LosTaskCB *runTask)
{
    runTask->timeSlice = 0;
    if (OsPriQueueIsEmpty(runTask->priority)) {
        return LOS_ERRNO_TSK_YIELD_NOT_ENOUGH_TASK;
    }

    /* timeSlice is 0: recharge here and queue at tail, as the helper would */
    runTask->timeSlice = g_schedTimeSlice;
    runTask->taskStatus |= OS_TASK_STATUS_READY;
    OsPriQueueEnqueue(&runTask->pendList, runTask->priority, PRI_QUEUE_TAIL);
    return LOS_OK;
}


UINT32 OsSchedSuspend(LosTaskCB *taskCB);

STATIC INLINE VOID OsSchedResume(LosTaskCB *taskCB, UINT32 intSave)
{
    if (taskCB->timeSlice > g_schedTimeSliceMin) {
        OsPriQueueEnqueue(&taskCB->pendList, taskCB->priority, PRI_QUEUE_HEAD);
    } else {
        taskCB->timeSlice = g_schedTimeSlice;
        OsPriQueueEnqueue(&taskCB->pendList, taskCB->priority, PRI_QUEUE_TAIL);
    }
    taskCB->taskStatus |= OS_TASK_STATUS_READY;
    SCHEDULER_UNLOCK(intSave);
}

VOID OsTickScanAdvance(SortLinkAttribute *sortLinkHeader);
VOID OsSchedDeleteSortLink(SortLinkAttribute *sortLinkHeader, SortLinkList *sortList);

VOID OsSchedTick(VOID);


LosTaskCB *OsSchedStart(VOID);

BOOL OsSchedTaskSwitch(VOID);

LosTaskCB *OsGetTopTask(VOID);

VOID OsSchedTimeConvertFreq(UINT32 oldFreq);

VOID OsSchedPreempt(VOID);

VOID OsSchedResched(VOID);
#if defined(LOSCFG_SCHED_LATENCY)
STATIC INLINE VOID OsTaskReSched(VOID)
{
    OsSchedResched();
}
#else
STATIC INLINE VOID OsTaskReSched(VOID)
{
    if (OS_INT_ACTIVE) {
        OsSetSchedFlag(INT_SUSPEND_DELETE_RESCH);
        return;
    }
    OsSchedResched();
}
#endif


STATIC INLINE VOID OsSysTaskSuspend(LosTaskCB *taskCB)
{
    (VOID)OsSchedSuspend(taskCB);
}

STATIC INLINE VOID OsSchedUnlock(VOID)
{
    LOS_SpinUnlock(&g_taskSpin);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* _LOS_SCHED_PRI_H */
