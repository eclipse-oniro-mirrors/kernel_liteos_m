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
#include "los_swtmr.h"
#include "los_swtmr_pri.h"
#include "los_debug.h"
#include "los_hook.h"
#if (LOSCFG_KERNEL_PM == 1)
#include "los_pm.h"
#endif
#if (LOSCFG_BASE_CORE_CPUP == 1)
#include "los_cpup_pri.h"
#endif
#if (LOSCFG_DEBUG_TOOLS == 1)
#include "los_debugtools.h"
#endif
#if (LOSCFG_KERNEL_SIGNAL == 1)
#include "los_signal.h"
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

    LOS_ASSERT(LOS_SpinHeld(&g_taskSpin));

    if (!OsPreemptableInSched()) {
        return;
    }

	runTask = OsCurrTaskGet();
	LOS_ASSERT(runTask != NULL);

#if defined(LOSCFG_SCHED_LATENCY) && (LOSCFG_KERNEL_SIGNAL == 1)
    if (OsSignalRestorePending()) {
        OsSchedTaskDeQueue(runTask);
        ArchTaskSchedule(runTask, runTask);
        return;
    }
#endif

    OsTimeSliceUpdate(runTask, OsGetCurrSchedTimeCycle());

    newTask = OsGetTopTask();
    LOS_ASSERT(newTask != NULL);

    OsSchedTaskDeQueue(newTask);

    if (runTask != newTask) {
        runTask->taskStatus &= ~OS_TASK_STATUS_RUNNING;
        newTask->taskStatus |= OS_TASK_STATUS_RUNNING;
        newTask->startTime = runTask->startTime;
#ifdef LOSCFG_KERNEL_SMP
        runTask->lastCpu = runTask->currCpu;
        newTask->currCpu = ArchCurrCpuid();
#endif

#if (LOSCFG_BASE_CORE_TSK_MONITOR == 1)
        OsTaskSwitchCheck(runTask, newTask);
#endif
        if (g_pfnUsrTskSwitchHook != NULL) {
            g_pfnUsrTskSwitchHook(runTask->taskId, newTask->taskId);
        }
        OsHookCall(LOS_HOOK_TYPE_TASK_SWITCHEDIN);
#if (LOSCFG_DEBUG_TOOLS == 1)
        OsSchedTraceRecord(newTask, runTask);
#endif
#ifdef LOSCFG_DEBUG_SCHED_STATISTICS
        OsSchedStat(runTask, newTask);
#endif
        OsCurrTaskSet(newTask);
    }

    OsSchedExpireTimeUpdate(newTask, runTask);

    if (runTask != newTask) {
        OsSetSchedFlag(INT_NO_RESCH);
        ArchTaskSchedule(newTask, runTask);
    }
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

    if (!OsPreemptable()) {
        return;
    }

    SCHEDULER_LOCK(intSave);

    /* add run task back to ready queue */
    runTask = OsCurrTaskGet();

    /*
     * OsTimeSliceUpdate here is needed before OsSchedTaskEnQueue to get
     * the correct timeSlice for head/tail decision. OsSchedResched will
     * call it again, but the second call has incTime ~= 0 (harmless).
     */
    OsTimeSliceUpdate(runTask, OsGetCurrSchedTimeCycle());

    OsSchedTaskEnQueue(runTask);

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

    OsTaskProcSignal();

    /* check if needs to schedule */
    percpu = OsPercpuGet();

    if (OsPreemptable()) {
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
        runTask->waitTimes = timeout;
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
        OsSchedTaskEnQueue(resumedTask);
    }
}

BOOL OsSchedPrioModify(LosTaskCB *taskCB, UINT16 priority)
{
    if (taskCB->taskStatus & OS_TASK_STATUS_READY) {
        OsSchedTaskDeQueue(taskCB);
        taskCB->priority = priority;
        OsSchedTaskEnQueue(taskCB);
        return TRUE;
    }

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

    if (taskCB->taskStatus & OS_TASK_STATUS_READY) {
        OsSchedTaskDeQueue(taskCB);
    }

#if (LOSCFG_KERNEL_PM == 1)
    BOOL isPmMode = OsIsPmMode();

    if ((taskCB->taskStatus & (OS_TASK_STATUS_PEND_TIME | OS_TASK_STATUS_DELAY)) && isPmMode) {
        OsSchedFreezeTask(taskCB);
    }
#endif

    taskCB->taskStatus |= OS_TASK_STATUS_SUSPEND;
    OsHookCall(LOS_HOOK_TYPE_MOVEDTASKTOSUSPENDEDLIST, taskCB);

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

VOID OsSchedTaskEnQueue(LosTaskCB *taskCB)
{
    LOS_ASSERT(!(taskCB->taskStatus & OS_TASK_STATUS_READY));

    if (taskCB->taskId != OsPercpuGet()->idleTaskId) {
        if (OsSchedTimeSliceReset(taskCB)) {
            OsPriQueueEnqueue(&taskCB->pendList, taskCB->priority, PRI_QUEUE_HEAD);
        } else {
            OsPriQueueEnqueue(&taskCB->pendList, taskCB->priority, PRI_QUEUE_TAIL);
        }
        OsHookCall(LOS_HOOK_TYPE_MOVEDTASKTOREADYSTATE, taskCB);
    }

    taskCB->taskStatus &= ~(OS_TASK_STATUS_PEND | OS_TASK_STATUS_SUSPEND |
                            OS_TASK_STATUS_DELAY | OS_TASK_STATUS_PEND_TIME);

    taskCB->taskStatus |= OS_TASK_STATUS_READY;
}

VOID OsSchedTaskDeQueue(LosTaskCB *taskCB)
{
    if (taskCB->taskStatus & OS_TASK_STATUS_READY) {
        if (taskCB->taskId != OsPercpuGet()->idleTaskId) {
            OsPriQueueDequeue(&taskCB->pendList);
        }

        taskCB->taskStatus &= ~OS_TASK_STATUS_READY;
    }
}

UINT32 OsSchedYield(VOID)
{
    LosTaskCB *runTask = OsCurrTaskGet();

    runTask->timeSlice = 0;
    if (OsPriQueueIsEmpty(runTask->priority)) {
        return LOS_ERRNO_TSK_YIELD_NOT_ENOUGH_TASK;
    }

    OsSchedTaskEnQueue(runTask);
    return LOS_OK;
}

VOID OsSchedResume(LosTaskCB *taskCB, UINT32 intSave)
{
    OsSchedTaskEnQueue(taskCB);
    SCHEDULER_UNLOCK(intSave);
}

VOID OsSchedSetIdleTaskSchedParam(LosTaskCB *idleTask)
{
    OsSchedTaskEnQueue(idleTask);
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

#if (LOSCFG_BASE_CORE_CPUP == 1)
    OsCpupStartToRun(OsCurrTaskGet()->taskId);
#endif

    newTask->startTime = OsGetCurrSchedTimeCycle();
    OsSchedTaskDeQueue(newTask);

    OsTickSysTimerStartTimeSet(newTask->startTime);

#if (LOSCFG_BASE_CORE_SWTMR == 1)
    OsSwtmrResponseTimeReset();
#endif

    PRINTK("cpu %u entering scheduler\n", ArchCurrCpuid());
    OS_SCHEDULER_SET(ArchCurrCpuid());

    OsSchedExpireTimeUpdate(newTask, newTask);

#ifdef LOSCFG_BOX
    /* BOX: enter the first task's MPU view before the initial dispatch,
     * so ArchStartToRun/__StartUserTask stays pure register loading
     * (no C call from asm, no PSP dependency). */
    BoxMpuSwitch(newTask->boxCB);
#ifdef LOSCFG_KERNEL_DYNLOAD
    /* dynload protection regions for the first owner (g_curBoxId already
     * reflects the kernel default here - the first task is a kernel task) */
    OsDlMemProtSwitch();
#endif
#endif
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
    OsTimeSliceUpdate(runTask, OsGetCurrSchedTimeCycle());

    if (runTask->taskStatus & (OS_TASK_STATUS_PEND_TIME | OS_TASK_STATUS_DELAY)) {
        SortLinkAttribute *head = &OsPercpuGet()->taskSortLink;
        OsSchedAddSortLink(head, &runTask->sortList, runTask->waitTimes);
    } else if (!(runTask->taskStatus & OS_TASK_BLOCKED_STATUS)) {
        OsSchedTaskEnQueue(runTask);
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
