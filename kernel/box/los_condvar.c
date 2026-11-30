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
#include "los_condvar_pri.h"
#include "los_interrupt.h"
#include "los_atomic.h"
#include "los_event_sid.h"
#include "los_mux_pri.h"
#include "los_mux.h"
#include "los_task_pri.h"
#include "los_task.h"
#include "los_box_pri.h"
#include "los_memory.h"
#include "los_sec_pri.h"
#include "securec.h"

#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_IPC_CONDVAR)

#define COND_EVENT_VAL        0x1U
#define COND_COUNTER_STEP     0x0004
#define COND_FLAGS_MASK       0x0003U
#define COND_COUNTER_MASK     (~COND_FLAGS_MASK)
#define COND_FLAGS_INITED     0x1
#define COND_FLAGS_DESTROYED  0x0
#define COND_EVENT_MASK       0x0fU

STATIC LOS_DL_LIST g_freeCondList;
STATIC LOS_DL_LIST g_freeBoxCondList[LOSCFG_BASE_BOX_MAX_LIMIT];

LITE_OS_SEC_BSS LosCondVarCB *g_osAllCond = NULL;
LITE_OS_SEC_BSS STATIC EntityObj g_kernelCondEntityArr[LOSCFG_BASE_IPC_CONDVAR_LIMIT];

STATIC_INLINE VOID OsEventNodeRecycle(PEVENT_CB_S eventNode, LOS_DL_LIST *freeList)
{
    LOS_ListTailInsert(freeList, &eventNode->stEventList);
}

LITE_OS_SEC_TEXT STATIC VOID OsCondInitInternal(LOS_DL_LIST *freeList, LosCondVarCB *condList, UINT32 listLen)
{
    LosCondVarCB *condCB = NULL;
    UINT32 idx;

    for (idx = 0; idx < listLen; idx++) {
        condCB = condList + idx;
        condCB->eventNode.uwEventID = 0;
        LOS_ListInit(&condCB->eventNode.stEventList);
        condCB->condCBId = idx;
        condCB->count = 0;
        condCB->value = COND_FLAGS_DESTROYED;
        OsEventNodeRecycle(&(condCB->eventNode), freeList);
    }
}

LITE_OS_SEC_TEXT STATIC PEVENT_CB_S OsCondEventCreate(UINT32 *ret, LOS_DL_LIST *freeList)
{
    LOS_DL_LIST *unusedEvt = NULL;
    PEVENT_CB_S eventCreated = NULL;
    *ret = LOS_OK;

    if (LOS_ListEmpty(freeList)) {
        *ret = LOS_ERRNO_COND_MAX_NUM_LIMIT;
        goto OUT;
    }

    unusedEvt = LOS_DL_LIST_FIRST(freeList);
    eventCreated = GET_COND_EVENT_LIST(unusedEvt);
    eventCreated->uwEventID = 0;
    LOS_ListDelete(unusedEvt);
    LOS_ListInit(&eventCreated->stEventList);

OUT:
    return eventCreated;
}

LITE_OS_SEC_TEXT_INIT UINT32 OsCondInit(VOID)
{
    if (LOSCFG_BASE_IPC_CONDVAR_LIMIT == 0) {
        return LOS_ERRNO_COND_MAX_NUM_LIMIT;
    }

    g_osAllCond = (LosCondVarCB *)LOS_MemAlloc(m_aucSysMem0,
                        LOSCFG_BASE_IPC_CONDVAR_LIMIT * sizeof(LosCondVarCB));
    if (g_osAllCond == NULL) {
        return LOS_ERRNO_COND_MAX_NUM_LIMIT;
    }
    (VOID)memset_s(g_osAllCond, LOSCFG_BASE_IPC_CONDVAR_LIMIT * sizeof(LosCondVarCB),
                   0, LOSCFG_BASE_IPC_CONDVAR_LIMIT * sizeof(LosCondVarCB));

    if (OsSIdModuleInit(LOS_SID_TYPE_COND, 0, g_kernelCondEntityArr,
                        (UINT32)LOSCFG_BASE_IPC_CONDVAR_LIMIT,
                        (UINT16)LOS_KERNEL_SID_HEAD) != LOS_OK) {
        return LOS_ERRNO_COND_INIT_SID;
    }

    LOS_ListInit(&g_freeCondList);
    OsCondInitInternal(&g_freeCondList, g_osAllCond, (UINT32)LOSCFG_BASE_IPC_CONDVAR_LIMIT);

    return LOS_OK;
}

LITE_OS_SEC_TEXT STATIC UINT32 OsCondResDestroy(const VOID *boxCB, const VOID *entityCB, VOID *recoverCB)
{
    (VOID)recoverCB;
    (VOID)boxCB;
    (VOID)entityCB;

    return OS_SID_RES_DESTROYED;
}

LITE_OS_SEC_TEXT_INIT UINT32 OsBoxCondInit(EntityObj *entityList, LosCondVarCB *condList,
                                           UINT32 listLen, UINT16 boxId)
{
    SIdModuleHandle handle;

    if ((entityList == NULL) || (condList == NULL) || (listLen == 0) ||
        (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return LOS_ERRNO_COND_PTR_NULL;
    }

    if (OsSIdModuleInit(LOS_SID_TYPE_COND, 0, entityList, listLen, boxId) != LOS_OK) {
        return LOS_ERRNO_COND_INIT_SID;
    }

    (VOID)memset(&handle, 0, sizeof(SIdModuleHandle));
    handle.destroyCb = OsCondResDestroy;
    OsSIdRegModuleHandle(LOS_SID_TYPE_COND, boxId, &handle);

    OsCondInitInternal(&g_freeBoxCondList[boxId], condList, listLen);

    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 OsBoxCondListInit(UINT16 boxId)
{
    if (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT) {
        return LOS_NOK;
    }
    LOS_ListInit(&g_freeBoxCondList[boxId]);
    return LOS_OK;
}

STATIC LITE_OS_SEC_TEXT VOID OsGetCondVarFreeList(const LosBoxCB *boxCB, LOS_DL_LIST **freeList)
{
    *freeList = ((OS_INT_ACTIVE || (boxCB == NULL)) ? &g_freeCondList :
                 &g_freeBoxCondList[boxCB->boxId]);
}

/* *sId is in/out: 0 allocates fresh, or bind to a sId from LOS_GenSId. */
UINT32 OsCondVarCreate(UINT32 *sId)
{
    UINT32 intSave, ret, newSId;
    SIdObj *sIdObj = NULL;
    PEVENT_CB_S eventCreated = NULL;
    LosCondVarCB *condCB = NULL;
    LOS_DL_LIST *freeList = NULL;

    if (sId == NULL) {
        return LOS_ERRNO_COND_PTR_NULL;
    }

    if (OsCheckValidDataAddr((UINTPTR)sId, sizeof(UINT32)) != LOS_OK) {
        return LOS_ERRNO_COND_INVAL_ADDR;
    }

    SCHEDULER_LOCK(intSave);
    newSId = *sId;
    if (OsSIdOwnerAndTypeCheck(newSId, (UINT32)LOS_SID_TYPE_COND) == LOS_OK) {
        /* only a kernel resource may be created from an interrupt */
        ret = OsSIdKernelResIntCheck(newSId);
        if (ret != LOS_OK) {
            goto FAILED;
        }
        if (OsSIdObjGet(newSId, &sIdObj) != LOS_OK) {
            newSId = 0;
        }
    } else {
        newSId = 0;
    }

    OsGetCondVarFreeList(OsGetCurBoxCB(), &freeList);
    eventCreated = OsCondEventCreate(&ret, freeList);
    if (eventCreated == NULL) {
        goto FAILED;
    }
    condCB = (LosCondVarCB *)(UINTPTR)eventCreated;

    if (newSId == 0) {
        if (OsSIdGenObj((UINT32)LOS_SID_TYPE_COND, condCB->condCBId, (VOID *)condCB, &newSId) != LOS_OK) {
            OsEventNodeRecycle(eventCreated, freeList);
            ret = LOS_ERRNO_COND_INIT_SID;
            goto FAILED;
        }
    } else {
        if (OsSIdBind((UINT32)LOS_SID_TYPE_COND, sIdObj, condCB->condCBId, (VOID *)condCB) != LOS_OK) {
            OsEventNodeRecycle(eventCreated, freeList);
            ret = LOS_ERRNO_COND_INIT_SID;
            goto FAILED;
        }
    }

    *sId = newSId;

    condCB->value = COND_FLAGS_INITED;
    condCB->count = 0;

    ret = LOS_OK;
FAILED:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

UINT32 OsCondVarDelete(UINT32 sId)
{
    UINT32 ret;
    UINT32 intSave;
    UINT32 ownerBoxId;
    PEVENT_CB_S eventCB = NULL;
    LosCondVarCB *cond = NULL;
    LOS_DL_LIST *freeList = NULL;

    ret = OsSIdOwnerAndTypeCheck(sId, (UINT32)LOS_SID_TYPE_COND);
    if (ret != LOS_OK) {
        return ret;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsEntityOwnerCheckbySId(sId);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    ret = OsSIdGetDataCB(sId, (UINT32)LOS_SID_TYPE_COND, (VOID **)(UINTPTR)&cond);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }
    eventCB = &cond->eventNode;
    if (!LOS_ListEmpty(&eventCB->stEventList) || (cond->count > 0)) {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_COND_SHOULD_NOT_DESTORY;
    }

    ownerBoxId = OsEntityOwnerGetBySid(sId);
    if (ownerBoxId == (UINT32)LOS_KERNEL_SID_HEAD) {
        freeList = &g_freeCondList;
    } else if (ownerBoxId < (UINT32)LOSCFG_BASE_BOX_MAX_LIMIT) {
        freeList = &g_freeBoxCondList[ownerBoxId];
    } else {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_COND_DEL_SID_OBJ;
    }

    ret = OsSIdObjDel(sId);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_COND_DEL_SID_OBJ;
    }

    eventCB->uwEventID = 0;
    LOS_ListTailInsert(freeList, &eventCB->stEventList);

    cond->value = COND_FLAGS_DESTROYED;
    cond->count = 0;

    SCHEDULER_UNLOCK(intSave);

    return ret;
}

STATIC VOID OsCondValueModify(LosCondVarCB *cond)
{
    UINT32 flags = ((UINT32)cond->value & COND_FLAGS_MASK);
    INT32 oldVal, newVal;

    for (;;) {
        oldVal = cond->value;
        newVal = (INT32)(((UINT32)(oldVal - COND_COUNTER_STEP) & COND_COUNTER_MASK) | flags);
        if (LOS_AtomicCmpXchg32bits((Atomic *)&cond->value, newVal, oldVal) == FALSE) {
            break;
        }
    }
}

UINT32 OsCondVarSignal(UINT32 sId, BOOL isBroadcast)
{
    UINT32 ret;
    BOOL once;
    BOOL needSched = FALSE;
    UINT32 intSave;
    LosCondVarCB *cond = NULL;
    UINT8 exitFlag = FALSE;

    SCHEDULER_LOCK(intSave);
    ret = OsSIdGetDataCB(sId, (UINT32)LOS_SID_TYPE_COND, (VOID **)(UINTPTR)&cond);
    if ((ret != LOS_OK) || (cond->count <= 0)) {
        goto EXIT;
    }

    if (isBroadcast == TRUE) {
        cond->count = 0;
        once = FALSE;
    } else {
        cond->count--;
        once = TRUE;
    }
    SCHEDULER_UNLOCK(intSave);

    OsCondValueModify(cond);

    SCHEDULER_LOCK(intSave);
    ret = OsEventWriteLockedSid(&cond->eventNode, COND_EVENT_VAL, once, &needSched);
    exitFlag = needSched;

EXIT:
    SCHEDULER_UNLOCK(intSave);

    if (exitFlag == TRUE) {
        LOS_Schedule();
    }

    return ret;
}

STATIC UINT32 OsCondWaitSub(LosCondVarCB *cond, INT32 oldValue, UINT32 ticks)
{
    UINT32 ret = LOS_OK;
    UINT32 intSave;
    PEVENT_CB_S eventCB = &cond->eventNode;

    SCHEDULER_LOCK(intSave);
    if (cond->value != oldValue) {
        eventCB->uwEventID &= ~COND_EVENT_VAL;
        goto OUT;
    }

    ret = OsEventReadSid(eventCB, COND_EVENT_MASK, LOS_WAITMODE_OR | LOS_WAITMODE_CLR, ticks);

OUT:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

STATIC VOID OsCountSub(LosCondVarCB *cond)
{
    UINT32 intSave;
    SCHEDULER_LOCK(intSave);
    if (cond->count > 0) {
        cond->count--;
    }
    SCHEDULER_UNLOCK(intSave);
}

/* mutexId: a mutex the caller already holds */
UINT32 OsCondVarWait(UINT32 sId, UINT32 mutexId, UINT32 absTicks)
{
    INT32 oldValue;
    UINT32 intSave;
    UINT32 ret;
    LosMuxCB *muxPended = NULL;
    const LosTaskCB *runTask = NULL;
    LosCondVarCB *cond = NULL;

    if (OS_INT_ACTIVE) {
        return LOS_ERRNO_COND_READ_IN_INTERRUPT;
    }

    ret = OsMuxGetCBLocked(mutexId, &muxPended);
    if (ret != LOS_OK) {
        return ret;
    }

    runTask = (const LosTaskCB *)OsCurrTaskGet();
    if (OsMuxErrorCheckFlag(muxPended) && (runTask != muxPended->owner)) {
        return LOS_ERRNO_COND_NOT_OWNER_PEND;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdGetDataCB(sId, (UINT32)LOS_SID_TYPE_COND, (VOID **)(UINTPTR)&cond);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    oldValue = cond->value;
    cond->count++;
    SCHEDULER_UNLOCK(intSave);

    (VOID)LOS_MuxPost(mutexId);

    ret = OsCondWaitSub(cond, oldValue, absTicks);

    (VOID)LOS_MuxPend(mutexId, LOS_WAIT_FOREVER);

    switch (ret) {
        case 0:
        case COND_EVENT_VAL:
            ret = LOS_OK;
            break;
        default:
            OsCountSub(cond);
            break;
    }

    return ret;
}

#endif /* LOSCFG_BOX && LOSCFG_BASE_IPC_CONDVAR */
