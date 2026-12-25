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

#include "los_sched_pri.h"
#include "los_mp_pri.h"
#include "los_task_base.h"
#include "los_priqueue_pri.h"
#include "los_task_pri.h"
#include "los_sched_debug_pri.h"
#include "los_tick.h"
#include "los_tick_pri.h"
#include "los_swtmr.h"
#include "los_swtmr_pri.h"
#include "los_trace.h"
#include "los_debug.h"
#include "los_hook.h"
#ifdef LOSCFG_KERNEL_PM
#include "los_pm_pri.h"
#endif
#ifdef LOSCFG_BASE_CORE_CPUP
#include "los_cpup_pri.h"
#endif
#ifdef LOSCFG_DEBUG_TOOLS
#include "los_debugtools.h"
#endif
#ifdef LOSCFG_KERNEL_SIGNAL
#include "los_signal_pri.h"
#endif

#define OS_TASK_BLOCKED_STATUS (OS_TASK_STATUS_PEND | OS_TASK_STATUS_SUSPEND | \
                                OS_TASK_STATUS_ZOMBIE | OS_TASK_STATUS_UNUSED)

/* ===========================================================================
 * Shared Functions (no #ifdef on tick mode)
 * ======================================================================== */

/*
 * Core scheduling decision. Assumes SCHEDULER_LOCK is already held
 * (or called from PendSV where interrupts are disabled by hardware).
 * Picks the next task, updates task states, sets runTask, and triggers
 * ArchTaskSchedule to perform the actual context switch.
 */
VOID OsSchedResched(VOID)
{
    LosTaskCB *runTask = NULL;
    LosTaskCB *newTask = NULL;
    UINT64 sharedCurrTime = 0;

    LOS_ASSERT(LOS_SpinHeld(&g_taskSpin));

    if (!OsPreemptableInSched()) {
        return;
    }

    runTask = OsCurrTaskGet();
    LOS_ASSERT(runTask != NULL);

#if defined(LOSCFG_SCHED_LATENCY) && defined(LOSCFG_KERNEL_SIGNAL)
    if (OsSignalRestorePending()) {
        OsSchedTaskDeQueue(runTask);
        ArchTaskSchedule(runTask, runTask);
        return;
    }
#endif

#if defined(LOSCFG_KERNEL_TICKLESS_GLOBAL)
    sharedCurrTime = OsGetCurrSchedTimeCycle();
    OsTimeSliceUpdate(runTask, sharedCurrTime);
#endif


    newTask = OsGetTopTask();
    LOS_ASSERT(newTask != NULL);

    newTask->taskStatus &= ~OS_TASK_STATUS_READY;

#if defined(LOSCFG_BASE_CORE_TIMESLICE)
    if (newTask->timeSlice <= g_schedTimeSliceMin) {
        newTask->timeSlice = g_schedTimeSlice;
    }
#endif

    if (runTask == newTask) {
        OsSchedExpireTimeUpdateTimed(newTask, runTask, sharedCurrTime);
        return;
    }

    runTask->taskStatus &= ~OS_TASK_STATUS_RUNNING;
    newTask->taskStatus |= OS_TASK_STATUS_RUNNING;
    OsTaskStartTimeSet(newTask, sharedCurrTime);

#ifdef LOSCFG_KERNEL_SMP
    runTask->lastCpu = runTask->currCpu;
    newTask->currCpu = ArchCurrCpuid();
#endif

#ifdef LOSCFG_BASE_CORE_TSK_MONITOR
    OsTaskSwitchCheck(runTask, newTask);
#endif

#if LOSCFG_TASK_USR_SWITCH_HOOK
    if (g_pfnUsrTskSwitchHook != NULL) {
        g_pfnUsrTskSwitchHook(runTask->taskId, newTask->taskId);
    }
#endif
    OsHookCall(LOS_HOOK_TYPE_TASK_SWITCHEDIN);
    LOS_TRACE(TASK_SWITCH, newTask->taskId, runTask->priority, runTask->taskStatus,
        newTask->priority, newTask->taskStatus);

#ifdef LOSCFG_DEBUG_TOOLS
    OsSchedTraceRecord(newTask, runTask);
#endif

#ifdef LOSCFG_DEBUG_SCHED_STATISTICS
    OsSchedStat(runTask, newTask);
#endif

    OsCurrTaskSet(newTask);

    OsSchedExpireTimeUpdateTimed(newTask, runTask, sharedCurrTime);

    ArchTaskSchedule(newTask, runTask);
}

/*
 * Called from task context (not interrupt). Acquires SCHEDULER_LOCK,
 * runs OsSchedResched, then releases. The actual context switch happens
 * inside ArchTaskSchedule (cpsie i triggers PendSV on Cortex-M).
 */
VOID OsSchedPreempt(VOID)
{
    LosTaskCB *runTask = NULL;
    UINT32 intSave;

    SCHEDULER_LOCK(intSave);

    if (!OsPreemptableInSched()) {
        SCHEDULER_UNLOCK(intSave);
        return;
    }

    /* add run task back to ready queue */
    runTask = OsCurrTaskGet();

    /*
     * OsTimeSliceUpdate here is needed before the head/tail decision to get
     * the correct timeSlice. OsSchedResched will
     * call it again, but the second call has incTime ~= 0 (harmless).
     */
#if defined(LOSCFG_KERNEL_TICKLESS_GLOBAL)
    OsTimeSliceUpdate(runTask, OsGetCurrSchedTimeCycle());
#endif

    runTask->taskStatus |= OS_TASK_STATUS_READY;

    if (runTask->taskId != OsPercpuGet()->idleTaskId) {
#ifdef LOSCFG_BASE_CORE_TIMESLICE
        if (runTask->timeSlice <= g_schedTimeSliceMin) {
            OsPriQueueEnqueue(&runTask->pendList, runTask->priority, PRI_QUEUE_TAIL);
        } else {
#endif
            OsPriQueueEnqueue(&runTask->pendList, runTask->priority, PRI_QUEUE_HEAD);
#ifdef LOSCFG_BASE_CORE_TIMESLICE
        }
#endif
        OsHookCall(LOS_HOOK_TYPE_MOVEDTASKTOREADYSTATE, runTask);
        LOS_TRACE(TASK_RESUME, runTask->taskId, runTask->taskStatus, runTask->priority);
    }

    /* reschedule to new thread */
    OsSchedResched();

    SCHEDULER_UNLOCK(intSave);
}

#ifndef LOSCFG_SCHED_LATENCY
/*
 * Description : Process pending schedFlag tagged by others cores
 */
LITE_OS_SEC_TEXT_MINOR VOID OsSchedProcSchedFlag(VOID)
{
    Percpu *percpu = NULL;

#ifdef LOSCFG_KERNEL_SMP
    OsTaskProcSignal();
#endif

    /* check if needs to schedule */
    percpu = OsPercpuGet();

#ifndef LOSCFG_KERNEL_SMP
    if (OsPreemptableInSched()) {
#else
    if (OsPreemptable()) {
#endif
        if (percpu->schedFlag == INT_PEND_RESCH) {
            OsSetSchedFlag(INT_NO_RESCH);
            OsSchedPreempt();
        }
#ifndef LOSCFG_KERNEL_SMP
        else if (percpu->schedFlag == INT_SUSPEND_DELETE_RESCH) {
            OsSetSchedFlag(INT_NO_RESCH);
            OsSchedResched();
        }
#endif
    }

    return;
}
#endif

/*
 * Description : pend a task in list
 * Input       : runTask    --- Task to be suspended
 *               list       --- wait task list
 *               timeOut    --- Expiry time
 */
VOID OsSchedWait(LosTaskCB *runTask, LOS_DL_LIST *list, UINT32 timeout)
{
    runTask->taskStatus |= OS_TASK_STATUS_PEND;
    LOS_ListTailInsert(list, &runTask->pendList);

    if (timeout != LOS_WAIT_FOREVER) {
        runTask->taskStatus |= OS_TASK_STATUS_PEND_TIME;
        OsTaskAdd2TimerList(runTask, timeout);
    }

    OsSchedResched();
}

/*
 * Description : Wakes the task from the pending list and adds the task to the priority queue.
 * Input       : resumedTask --- resumed task
 */
VOID OsSchedWake(LosTaskCB *resumedTask)
{
    LOS_ListDelete(&resumedTask->pendList);

    resumedTask->taskStatus &= ~OS_TASK_STATUS_PEND;
    if (resumedTask->taskStatus & OS_TASK_STATUS_PEND_TIME) {
        OsTimerListDelete(resumedTask);
        resumedTask->taskStatus &= ~OS_TASK_STATUS_PEND_TIME;
    }

    if (!(resumedTask->taskStatus & OS_TASK_STATUS_SUSPEND)) {
        resumedTask->taskStatus |= OS_TASK_STATUS_READY;
        OsPriQueueEnqueue(&resumedTask->pendList, resumedTask->priority, PRI_QUEUE_TAIL);
        OsHookCall(LOS_HOOK_TYPE_MOVEDTASKTOREADYSTATE, resumedTask);
        LOS_TRACE(TASK_RESUME, resumedTask->taskId, resumedTask->taskStatus, resumedTask->priority);
    }
}

BOOL OsSchedPrioModify(LosTaskCB *taskCB, UINT16 priority)
{
    if (taskCB->taskStatus & OS_TASK_STATUS_READY) {
        OsPriQueueDequeue(&taskCB->pendList);
        taskCB->priority = priority;
        OsPriQueueEnqueue(&taskCB->pendList, taskCB->priority, PRI_QUEUE_TAIL);
        OsHookCall(LOS_HOOK_TYPE_MOVEDTASKTOREADYSTATE, taskCB);
        LOS_TRACE(TASK_RESUME, taskCB->taskId, taskCB->taskStatus, taskCB->priority);
        return TRUE;
    }

    LOS_TRACE(TASK_PRIOSET, taskCB->taskId, taskCB->taskStatus, taskCB->priority, priority);
    taskCB->priority = priority;
    OsHookCall(LOS_HOOK_TYPE_TASK_PRIMODIFY, taskCB, taskCB->priority);
    if (taskCB->taskStatus & OS_TASK_STATUS_RUNNING) {
        return TRUE;
    }

    return FALSE;
}

UINT32 OsSchedSuspend(LosTaskCB *taskCB)
{
    UINT32 intSave;
    UINT16 tempStatus;
    UINT32 errRet = LOS_OK;

    SCHEDULER_LOCK(intSave);

    tempStatus = taskCB->taskStatus;
    if (tempStatus & OS_TASK_STATUS_UNUSED) {
        errRet = LOS_ERRNO_TSK_NOT_CREATED;
        goto LOS_RETURN;
    }

    if (tempStatus & OS_TASK_STATUS_ZOMBIE) {
        errRet = LOS_ERRNO_TSK_IS_ZOMBIE;
        goto LOS_RETURN;
    }

    if (tempStatus & OS_TASK_STATUS_SUSPEND) {
        errRet = LOS_ERRNO_TSK_ALREADY_SUSPENDED;
        goto LOS_RETURN;
    }

    if (tempStatus & OS_TASK_STATUS_RUNNING) {
        if (!OsTaskSuspendCheckOnRun(taskCB, &errRet)) {
            goto LOS_RETURN;
        }
    }

    if (tempStatus & OS_TASK_STATUS_READY) {
        OsPriQueueDequeue(&taskCB->pendList);
        taskCB->taskStatus &= ~OS_TASK_STATUS_READY;
    }

#ifdef LOSCFG_KERNEL_PM
    BOOL isPmMode = OsIsPmMode();

    if ((taskCB->taskStatus & (OS_TASK_STATUS_PEND_TIME | OS_TASK_STATUS_DELAY)) && isPmMode) {
        OsSchedFreezeTask(taskCB);
    }
#endif

    taskCB->taskStatus |= OS_TASK_STATUS_SUSPEND;
    OsHookCall(LOS_HOOK_TYPE_MOVEDTASKTOSUSPENDEDLIST, taskCB);
    LOS_TRACE(TASK_SUSPEND, taskCB->taskId, taskCB->taskStatus, OsCurrTaskGet()->taskId);

    if (taskCB->taskStatus & OS_TASK_STATUS_RUNNING) {
        OsTaskReSched();
    }

LOS_RETURN:
    SCHEDULER_UNLOCK(intSave);
    return errRet;
}

VOID OsSchedAddSortLink(SortLinkAttribute *sortLinkHeader, SortLinkList *sortList, UINT32 waitTicks)
{
    OsSchedSortLinkAdvance(sortLinkHeader);
    sortList->idxRollNum = OsTickWaitToDelta(waitTicks);
    OsAdd2SortLink(sortLinkHeader, sortList);
}

VOID OsSchedDeleteSortLink(SortLinkAttribute *sortLinkHeader, SortLinkList *sortList)
{
    OsSchedSortLinkAdvance(sortLinkHeader);
    OsDeleteSortLink(sortLinkHeader, sortList);
    OsSchedResetSchedResponseTime(0);
}

VOID OsSchedTaskDeQueue(LosTaskCB *taskCB)
{
#if defined(LOSCFG_SCHED_LATENCY) && defined(LOSCFG_KERNEL_SIGNAL)
    if ((taskCB->taskStatus & OS_TASK_STATUS_READY) == 0) {
        return;
    }
#endif

    if (taskCB->taskId != OsPercpuGet()->idleTaskId) {
        OsPriQueueDequeue(&taskCB->pendList);
    }

    taskCB->taskStatus &= ~OS_TASK_STATUS_READY;
}

LosTaskCB *OsSchedStart(VOID)
{
    UINT32 intSave;

    LOS_SpinLockSave(&g_taskSpin, &intSave);
    LosTaskCB *newTask = OsGetTopTask();

    newTask->taskStatus |= OS_TASK_STATUS_RUNNING;
#ifdef LOSCFG_KERNEL_SMP
    newTask->currCpu = ArchCurrCpuid();
#endif
    OsCurrTaskSet(newTask);

#ifdef LOSCFG_BASE_CORE_CPUP
    OsCpupStartToRun(OsCurrTaskGet()->taskId);
#endif

    UINT64 startTime = OsGetCurrSchedTimeCycle();

    OsTaskStartTimeSet(newTask, startTime);
    OsTickSysTimerStartTimeSet(startTime);
    newTask->taskStatus &= ~OS_TASK_STATUS_READY;

#ifdef LOSCFG_BASE_CORE_SWTMR
    OsSwtmrResponseTimeReset();
#endif

    PRINTK("cpu %u entering scheduler\n", ArchCurrCpuid());
    OS_SCHEDULER_SET(ArchCurrCpuid());

    OsSchedExpireTimeUpdate(newTask, newTask);

    ArchStartToRun(newTask);
    return newTask;
}

/*
 * Legacy interface — kept for compatibility. Now just calls OsSchedResched.
 * Called from PendSV handler (Cortex-M) when schedFlag indicates a pending
 * reschedule that hasn't been resolved yet.
 */
BOOL OsSchedTaskSwitch(VOID)
{
    LosTaskCB *runTask = OsCurrTaskGet();
    BOOL needEnQueue;

    OsTimeSliceUpdate(runTask, OsGetCurrSchedTimeCycle());

    /* delayed / timed-pend tasks are already armed in task sortlink; don't re-arm/requeue */
    needEnQueue = !(runTask->taskStatus & (OS_TASK_STATUS_PEND_TIME | OS_TASK_STATUS_DELAY |
                                           OS_TASK_BLOCKED_STATUS));

    if (needEnQueue) {
        LOS_ASSERT(!(runTask->taskStatus & OS_TASK_STATUS_READY));
        if (runTask->taskId != OsPercpuGet()->idleTaskId) {
            if (runTask->timeSlice > g_schedTimeSliceMin) {
                OsPriQueueEnqueue(&runTask->pendList, runTask->priority, PRI_QUEUE_HEAD);
            } else {
                runTask->timeSlice = g_schedTimeSlice;
                OsPriQueueEnqueue(&runTask->pendList, runTask->priority, PRI_QUEUE_TAIL);
            }
            OsHookCall(LOS_HOOK_TYPE_MOVEDTASKTOREADYSTATE, runTask);
            LOS_TRACE(TASK_RESUME, runTask->taskId, runTask->taskStatus, runTask->priority);
        }
        runTask->taskStatus |= OS_TASK_STATUS_READY;
    }

    OsSchedResched();
#ifdef LOSCFG_SCHED_LATENCY
    return (OsCurrTaskGet() != g_oldTask);
#else
    return (OsCurrTaskGet() != runTask);
#endif
}

#ifndef LOSCFG_SCHED_LATENCY
/*
 * Just like OsSchedPreempt, except this function will do the OS_INT_ACTIVE
 * check, in case the schedule taken place in the middle of an interrupt.
 */
VOID LOS_Schedule(VOID)
{
    if (OsCheckKernelRunning()) {
        if (OS_INT_ACTIVE) {
            OsSetSchedFlag(INT_PEND_RESCH);
        } else {
            OsSchedPreempt();
        }
    }
}
#else  /* !LOSCFG_SCHED_LATENCY */
/* There is no need to support latency sched interface after interrupt in Cortex-M */
VOID LOS_Schedule(VOID)
{
    if (OsCheckKernelRunning()) {
        OsSchedPreempt();
    }
}
#endif /* LOSCFG_SCHED_LATENCY */
