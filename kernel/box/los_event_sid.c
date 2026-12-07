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

#include "los_event_sid.h"
#include "los_typedef.h"
#include "los_error.h"
#include "los_event.h"
#include "los_task_pri.h"
#include "los_box_pri.h"
#include "los_sec_pri.h"
#include "los_memory.h"
#include "los_interrupt.h"
#include "securec.h"

extern UINT32 OsEventReadWithId(UINT32 sId, UINT32 eventType, UINT32 eventMask,
                                UINT32 mode, UINT32 timeout);
extern UINT32 OsEventWriteWithId(UINT32 sId, UINT32 events, BOOL once,
                                 UINT32 eventType, UINT32 retMode);

#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)

STATIC UINT32 OsEventParamCheckSid(const VOID *ptr, UINT32 eventMask, UINT32 mode)
{
    if (ptr == NULL) {
        return LOS_ERRNO_EVENT_PTR_NULL;
    }
    if (eventMask == 0) {
        return LOS_ERRNO_EVENT_EVENTMASK_INVALID;
    }
    if (eventMask & LOS_ERRTYPE_ERROR) {
        return LOS_ERRNO_EVENT_SETBIT_INVALID;
    }
    if (((mode & LOS_WAITMODE_OR) && (mode & LOS_WAITMODE_AND)) ||
        (mode & ~(LOS_WAITMODE_OR | LOS_WAITMODE_AND | LOS_WAITMODE_CLR)) ||
        !(mode & (LOS_WAITMODE_OR | LOS_WAITMODE_AND))) {
        return LOS_ERRNO_EVENT_FLAGS_INVALID;
    }
    return LOS_OK;
}

STATIC UINT32 OsEventPollSid(UINT32 *eventId, UINT32 eventMask, UINT32 mode)
{
    UINT32 ret = 0;

    LOS_ASSERT(ArchIntLocked());
    LOS_ASSERT(LOS_SpinHeld(&g_taskSpin));

    if (mode & LOS_WAITMODE_OR) {
        if ((*eventId & eventMask) != 0) {
            ret = *eventId & eventMask;
        }
    } else {
        if ((eventMask != 0) && (eventMask == (*eventId & eventMask))) {
            ret = *eventId & eventMask;
        }
    }

    if (ret && (mode & LOS_WAITMODE_CLR)) {
        *eventId = *eventId & ~ret;
    }

    return ret;
}

UINT32 OsEventReadSid(PEVENT_CB_S eventCB, UINT32 eventMask, UINT32 mode, UINT32 timeout)
{
    UINT32 ret;
    LosTaskCB *runTask = OsCurrTaskGet();

    ret = OsEventPollSid(&eventCB->uwEventID, eventMask, mode);
    if (ret == 0) {
        if (timeout == 0) {
            return ret;
        }
        if (!OsPreemptableInSched()) {
            return LOS_ERRNO_EVENT_READ_IN_LOCK;
        }
        runTask->eventMask = eventMask;
        runTask->eventMode = mode;
        OsSchedWait(runTask, &eventCB->stEventList, timeout);
        if (runTask->taskStatus & OS_TASK_STATUS_TIMEOUT) {
            runTask->taskStatus &= ~OS_TASK_STATUS_TIMEOUT;
            return LOS_ERRNO_EVENT_READ_TIMEOUT;
        }
        ret = OsEventPollSid(&eventCB->uwEventID, eventMask, mode);
    }
    return ret;
}

/* caller holds the scheduler lock */
UINT32 OsEventWriteLockedSid(PEVENT_CB_S eventCB, UINT32 events, BOOL once, BOOL *needSched)
{
    LosTaskCB *resumedTask = NULL;
    LosTaskCB *nextTask = NULL;
    UINT8 exitFlag = 0;

    if (eventCB == NULL) {
        return LOS_ERRNO_EVENT_PTR_NULL;
    }
    if ((eventCB->stEventList.pstNext == NULL) || (eventCB->stEventList.pstPrev == NULL)) {
        return LOS_ERRNO_EVENT_NOT_INITIALIZED;
    }
    if (events & LOS_ERRTYPE_ERROR) {
        return LOS_ERRNO_EVENT_SETBIT_INVALID;
    }

    eventCB->uwEventID |= events;
    if (!LOS_ListEmpty(&eventCB->stEventList)) {
        for (resumedTask = LOS_DL_LIST_ENTRY((&eventCB->stEventList)->pstNext, LosTaskCB, pendList);
             &resumedTask->pendList != &eventCB->stEventList;) {
            nextTask = LOS_DL_LIST_ENTRY(resumedTask->pendList.pstNext, LosTaskCB, pendList);
            if (((resumedTask->eventMode & LOS_WAITMODE_OR) && ((resumedTask->eventMask & events) != 0)) ||
                ((resumedTask->eventMode & LOS_WAITMODE_AND) &&
                 ((resumedTask->eventMask & eventCB->uwEventID) == resumedTask->eventMask))) {
                exitFlag = 1;
                OsSchedWake(resumedTask);
            }
            if (once == TRUE) {
                break;
            }
            resumedTask = nextTask;
        }
    }
    *needSched = (exitFlag == 1);
    return LOS_OK;
}

STATIC UINT32 OsTaskIdSecCheck(UINT32 taskId)
{
    UINT32 taskStatus;
    UINT32 taskIdx;
    LosBoxCB *boxCB = NULL;
    LosTaskCB *taskCB = NULL;

    if (taskId < (UINT32)LOSCFG_BASE_CORE_TSK_LIMIT) {
        taskStatus = OS_TCB_FROM_TID(taskId)->taskStatus;
    } else {
        taskIdx = OS_BOX_GET_ID(taskId);
        if (OS_BOX_GET_BID(taskId) >= LOSCFG_BASE_BOX_MAX_LIMIT) {
            return LOS_ERRNO_EVENT_SEC_TSK_INVALID;
        }
        boxCB = &g_userBoxCBArr[OS_BOX_GET_BID(taskId)];
        if ((taskIdx >= boxCB->boxResTaskNum) || (boxCB->boxResTaskList == NULL)) {
            return LOS_ERRNO_EVENT_SEC_TSK_INVALID;
        }
        taskCB = &((LosTaskCB *)(VOID *)boxCB->boxResTaskList)[taskIdx];
        /* the pool TCB stores the ENCODED id: compare encoded against encoded */
        if (taskCB->taskId != taskId) {
            return LOS_ERRNO_EVENT_SEC_TSK_INVALID;
        }
        taskStatus = taskCB->taskStatus;
    }
    if ((taskStatus & OS_TASK_STATUS_UNUSED) != 0) {
        return LOS_ERRNO_EVENT_SEC_TSK_INVALID;
    }
    return LOS_OK;
}

STATIC LOS_DL_LIST g_evtFreeList[LOSCFG_BASE_BOX_MAX_LIMIT];

LITE_OS_SEC_BSS LosEventCB *g_osAllEvent = NULL;
STATIC LITE_OS_SEC_BSS LOS_DL_LIST g_evtKernelFreeList;
LITE_OS_SEC_BSS STATIC EntityObj g_kernelEvtEntityArr[LOSCFG_BASE_IPC_EVENT_LIMIT];

LITE_OS_SEC_TEXT_INIT UINT32 OsEventInit(VOID)
{
    LosEventCB *eventNode = NULL;
    UINT32 index;

    if (LOSCFG_BASE_IPC_EVENT_LIMIT == 0) {
        return LOS_ERRNO_EVENT_SEC_MAX_NUM_LIMIT;
    }

    g_osAllEvent = (LosEventCB *)LOS_MemAlloc(m_aucSysMem0,
                                              LOSCFG_BASE_IPC_EVENT_LIMIT * sizeof(LosEventCB));
    if (g_osAllEvent == NULL) {
        return LOS_ERRNO_EVENT_SEC_MAX_NUM_LIMIT;
    }

    LOS_ListInit(&g_evtKernelFreeList);

    if (OsSIdModuleInit(LOS_SID_TYPE_EVT, 0, g_kernelEvtEntityArr,
                        (UINT32)LOSCFG_BASE_IPC_EVENT_LIMIT,
                        (UINT16)LOS_KERNEL_SID_HEAD) != LOS_OK) {
        return LOS_ERRNO_EVENT_SEC_MAX_NUM_LIMIT;
    }

    for (index = 0; index < (UINT32)LOSCFG_BASE_IPC_EVENT_LIMIT; index++) {
        eventNode = g_osAllEvent + index;
        eventNode->eventCBId = index;
        (VOID)LOS_EventInit(&eventNode->eventNode);
        LOS_ListTailInsert(&g_evtKernelFreeList, &eventNode->eventNode.stEventList);
    }
    return LOS_OK;
}

STATIC LITE_OS_SEC_TEXT VOID OsGetEventFreeList(const LosBoxCB *boxCB, LOS_DL_LIST **freeList)
{
    *freeList = ((OS_INT_ACTIVE || (boxCB == NULL)) ? &g_evtKernelFreeList :
                 &g_evtFreeList[boxCB->boxId]);
}

LITE_OS_SEC_TEXT_INIT UINT32 OsBoxEventInit(EntityObj *entityList, LosEventCB *evtList,
                                            UINT32 listLen, UINT16 boxId)
{
    UINT32 i;

    if ((entityList == NULL) || (evtList == NULL) || (listLen == 0) ||
        (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return LOS_ERRNO_EVENT_SEC_MAX_NUM_LIMIT;
    }

    if (OsSIdModuleInit(LOS_SID_TYPE_EVT, 0, entityList, listLen, boxId) != LOS_OK) {
        return LOS_ERRNO_SEC_INVALID_SIDMODULE;
    }

    LOS_ListInit(&g_evtFreeList[boxId]);
    for (i = 0; i < listLen; i++) {
        evtList[i].eventCBId = i;
        (VOID)LOS_EventInit(&evtList[i].eventNode);
        LOS_ListTailInsert(&g_evtFreeList[boxId], &evtList[i].eventNode.stEventList);
    }
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 OsBoxEventListInit(UINT16 boxId)
{
    if (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT) {
        return LOS_NOK;
    }
    LOS_ListInit(&g_evtFreeList[boxId]);
    return LOS_OK;
}

STATIC UINT32 OsEventGetCB(UINT32 sId, PEVENT_CB_S *eventCB, UINT32 eventType)
{
    UINT32 ret;

    if (eventType == (UINT32)OS_EVENT_ID_TYPE_CURTASK) {
        *eventCB = &OsCurrTaskGet()->event;
        return LOS_OK;
    }

    if (eventType == (UINT32)OS_EVENT_ID_TYPE_TASK) {
        ret = OsTaskIdSecCheck(sId);
        if (ret != LOS_OK) {
            return ret;
        }
        /* user code may only signal tasks of its own box; the kernel
         * reaches this from any task to wake a box timer task */
        if (OsBoxHasUserParams() && (OsTaskIdPermCheck(sId) != LOS_OK)) {
            return LOS_ERRNO_EVENT_SEC_TSK_INVALID;
        }
        if (sId < (UINT32)LOSCFG_BASE_CORE_TSK_LIMIT) {
            *eventCB = &OS_TCB_FROM_TID(sId)->event;
        } else {
            LosBoxCB *boxCB = &g_userBoxCBArr[OS_BOX_GET_BID(sId)];
            LosTaskCB *taskCB = &((LosTaskCB *)(VOID *)boxCB->boxResTaskList)[OS_BOX_GET_ID(sId)];
            *eventCB = &taskCB->event;
        }
        return LOS_OK;
    }

    if (eventType != (UINT32)OS_EVENT_ID_TYPE_EVENT) {
        return LOS_ERRNO_EVENT_SEC_ID_TYPE_INVALID;
    }
    return OsSIdGetDataCB(sId, (UINT32)LOS_SID_TYPE_EVT, (VOID **)eventCB);
}

LITE_OS_SEC_TEXT UINT32 LOS_EventCreate(UINT32 *sId)
{
    UINT32 intSave;
    UINT32 newSId;
    UINT32 secRet;
    const LosBoxCB *boxCB = NULL;
    LOS_DL_LIST *freeList = NULL;
    LosEventCB *eventNode = NULL;
    PEVENT_CB_S eventCreated = NULL;

    if (OS_CHECK_USER_OUTPUT(sId) != LOS_OK) {
        return LOS_ERRNO_EVENT_PTR_NULL;
    }

    if (OsCheckValidDataAddr((UINTPTR)sId, sizeof(UINT32)) != LOS_OK) {
        return LOS_ERRNO_EVENT_INVAL_ADDR;
    }

    SCHEDULER_LOCK(intSave);

    boxCB = OsGetCurBoxCB();
    OsGetEventFreeList(boxCB, &freeList);
    if ((freeList->pstNext == NULL) || LOS_ListEmpty(freeList)) {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_EVENT_SEC_MAX_NUM_LIMIT;
    }

    eventCreated = LOS_DL_LIST_ENTRY(LOS_DL_LIST_FIRST(freeList),
                                     EVENT_CB_S, stEventList);
    eventNode = (LosEventCB *)(VOID *)eventCreated;
    LOS_ListDelete(LOS_DL_LIST_FIRST(freeList));
    eventCreated->uwEventID = 0;
    LOS_ListInit(&eventCreated->stEventList);

    secRet = OsSIdGenObj((UINT32)LOS_SID_TYPE_EVT, eventNode->eventCBId,
                         (VOID *)eventCreated, &newSId);
    if (secRet != LOS_OK) {
        LOS_ListTailInsert(freeList, &eventCreated->stEventList);
        SCHEDULER_UNLOCK(intSave);
        return secRet;
    }

    SCHEDULER_UNLOCK(intSave);

    *sId = newSId;
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 LOS_EventDelete(UINT32 sId)
{
    UINT32 ret;
    UINT32 intSave;
    PEVENT_CB_S eventCB = NULL;
    LOS_DL_LIST *freeList = NULL;
    UINT16 boxId;

    if (OS_GET_SID_TYPE(sId) != (UINT32)LOS_SID_TYPE_EVT) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }
    boxId = OS_GET_SID_BOXID(sId);
    if (boxId == (UINT16)LOS_KERNEL_SID_HEAD) {
        freeList = &g_evtKernelFreeList;
    } else if (boxId < (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT) {
        freeList = &g_evtFreeList[boxId];
    } else {
        return LOS_ERRNO_EVENT_SEC_DEL_SID_OBJ;
    }
    if (freeList->pstNext == NULL) {
        return LOS_ERRNO_EVENT_SEC_DEL_SID_OBJ;
    }

    SCHEDULER_LOCK(intSave);

    ret = OsSIdGetDataCB(sId, (UINT32)LOS_SID_TYPE_EVT, (VOID **)&eventCB);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    /* a box may delete only the events its own box owns: neither kernel
     * events nor those of another box */
    if ((OsSIdKernelResClaimCheck(sId) != LOS_OK) || (OsEntityOwnerCheckbySId(sId) != LOS_OK)) {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_SEC_PERM_DENIED;
    }

    if (!LOS_ListEmpty(&eventCB->stEventList)) {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_EVENT_SHOULD_NOT_DESTROYED;
    }

    eventCB->uwEventID = 0;
    LOS_ListTailInsert(freeList, &eventCB->stEventList);

    (VOID)OsSIdObjDel(sId);

    SCHEDULER_UNLOCK(intSave);
    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR UINT32 LOS_EventPollWithSId(UINT32 sId, UINT32 eventMask, UINT32 mode)
{
    UINT32 ret;
    UINT32 intSave;
    PEVENT_CB_S eventCB = NULL;

    SCHEDULER_LOCK(intSave);

    ret = OsSIdGetDataCB(sId, (UINT32)LOS_SID_TYPE_EVT, (VOID **)&eventCB);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    ret = OsEventParamCheckSid((const VOID *)eventCB, eventMask, mode);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    ret = OsEventPollSid(&eventCB->uwEventID, eventMask, mode);
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

LITE_OS_SEC_TEXT_MINOR UINT32 LOS_EventReadWithSId(UINT32 sId, UINT32 eventMask,
                                                   UINT32 mode, UINT32 timeout)
{
    return OsEventReadWithId(sId, (UINT32)OS_EVENT_ID_TYPE_EVENT, eventMask, mode, timeout);
}

LITE_OS_SEC_TEXT_MINOR UINT32 LOS_EventWriteWithSId(UINT32 sId, UINT32 events)
{
    return OsEventWriteWithId(sId, events, FALSE, (UINT32)OS_EVENT_ID_TYPE_EVENT,
        (UINT32)OS_EVENT_MODE_RETURN_NONE);
}

LITE_OS_SEC_TEXT_MINOR UINT32 LOS_EventWriteOnceWithSId(UINT32 sId, UINT32 events)
{
    return OsEventWriteWithId(sId, events, TRUE, (UINT32)OS_EVENT_ID_TYPE_EVENT,
        (UINT32)OS_EVENT_MODE_RETURN_NONE);
}

LITE_OS_SEC_TEXT_MINOR UINT32 LOS_EventClearWithSId(UINT32 sId, UINT32 events)
{
    UINT32 ret;
    UINT32 intSave;
    PEVENT_CB_S eventCB = NULL;

    SCHEDULER_LOCK(intSave);

    ret = OsSIdGetDataCB(sId, (UINT32)LOS_SID_TYPE_EVT, (VOID **)&eventCB);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    eventCB->uwEventID &= events;
    SCHEDULER_UNLOCK(intSave);
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 OsEventReadWithId(UINT32 sId, UINT32 eventType, UINT32 eventMask,
                                          UINT32 mode, UINT32 timeout)
{
    UINT32 ret;
    UINT32 intSave;
    PEVENT_CB_S eventCB = NULL;
    LosTaskCB *runTask = NULL;

    if (eventType == (UINT32)OS_EVENT_ID_TYPE_TASK) {
        return LOS_ERRNO_EVENT_SEC_TSK_INVALID;
    }

    if (OS_INT_ACTIVE) {
        return LOS_ERRNO_EVENT_READ_IN_INTERRUPT;
    }

    runTask = OsCurrTaskGet();
    if (runTask->taskFlags & OS_TASK_FLAG_SYSTEM) {
        PRINT_DEBUG("Warning: DO NOT recommend to use %s in system tasks.\n", __FUNCTION__);
        return LOS_ERRNO_EVENT_READ_IN_SYSTEM_TASK;
    }

    SCHEDULER_LOCK(intSave);

    ret = OsEventGetCB(sId, &eventCB, eventType);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    ret = OsEventParamCheckSid((const VOID *)eventCB, eventMask, mode);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    if ((eventCB->stEventList.pstNext == NULL) || (eventCB->stEventList.pstPrev == NULL)) {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_EVENT_NOT_INITIALIZED;
    }

    ret = OsEventReadSid(eventCB, eventMask, mode, timeout);
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

LITE_OS_SEC_TEXT UINT32 OsEventWriteWithId(UINT32 sId, UINT32 events, BOOL once,
                                           UINT32 eventType, UINT32 retMode)
{
    UINT32 ret;
    UINT32 retVal = LOS_OK;
    UINT32 intSave;
    BOOL needSched = FALSE;
    PEVENT_CB_S eventCB = NULL;

    if (events & LOS_ERRTYPE_ERROR) {
        return LOS_ERRNO_EVENT_SETBIT_INVALID;
    }

    SCHEDULER_LOCK(intSave);

    ret = OsEventGetCB(sId, &eventCB, eventType);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    if (retMode == (UINT32)OS_EVENT_MODE_RETURN_BEFORE) {
        retVal = eventCB->uwEventID;
    }

    ret = OsEventWriteLockedSid(eventCB, events, once, &needSched);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    if (retMode == (UINT32)OS_EVENT_MODE_RETURN_AFTER) {
        retVal = eventCB->uwEventID;
    }

    SCHEDULER_UNLOCK(intSave);

    if (needSched == TRUE) {
        LOS_Schedule();
    }

    return retVal;
}

LITE_OS_SEC_TEXT_MINOR UINT32 LOS_TaskEventRead(UINT32 event, UINT32 timeout)
{
    return OsEventReadWithId(0, (UINT32)OS_EVENT_ID_TYPE_CURTASK, event,
        (LOS_WAITMODE_OR | LOS_WAITMODE_CLR), timeout);
}

LITE_OS_SEC_TEXT_MINOR UINT32 LOS_TaskEventWrite(UINT32 taskId, UINT32 event)
{
    return OsEventWriteWithId(taskId, event, FALSE, (UINT32)OS_EVENT_ID_TYPE_TASK,
        (UINT32)OS_EVENT_MODE_RETURN_NONE);
}

#endif /* LOSCFG_BOX && LOSCFG_BASE_IPC_EVENT */
