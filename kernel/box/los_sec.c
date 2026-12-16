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
#include "los_sec_pri.h"
#include "los_box_pri.h"
#include "los_task_pri.h"
#include "los_interrupt.h"
#include "securec.h"
#ifdef LOSCFG_BASE_IPC_QUEUE
#include "los_memory.h"
#include "los_queue.h"
#endif

#ifdef LOSCFG_BOX

LITE_OS_SEC_BSS STATIC SIdObj g_kernelSIdPoolArr[LOSCFG_KERNEL_SID_LIMIT];
SIdObj *g_kernelAllSId = g_kernelSIdPoolArr;

LITE_OS_SEC_BSS STATIC SIdModule g_kernelSIdMods[LOS_SID_MOD_NUM];
LITE_OS_SEC_BSS STATIC SIdModule g_boxSIdMods[LOS_SID_MOD_NUM][LOSCFG_BASE_BOX_MAX_LIMIT];

SIdModule *OsSIdModListGet(UINT32 type, UINT16 boxId)
{
    if (type >= LOS_SID_MOD_NUM) {
        return NULL;
    }
    if (boxId == (UINT16)LOS_KERNEL_SID_HEAD) {
        return &g_kernelSIdMods[type];
    }
    if (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT) {
        return NULL;
    }
    return &g_boxSIdMods[type][boxId];
}

UINT32 OsSIdModuleInit(UINT32 moduleType, UINT8 permType,
                       EntityObj *entityList, UINT32 listLen, UINT16 boxId)
{
    SIdModule *mod = NULL;
    UINT32 idx;

    if ((entityList == NULL) || (listLen == 0) || (moduleType >= LOS_SID_MOD_NUM)) {
        return LOS_ERRNO_SEC_INVALID_SIDMODULE;
    }
    mod = OsSIdModListGet(moduleType, boxId);
    if (mod == NULL) {
        return LOS_ERRNO_SEC_INVALID_BOXID;
    }
#ifdef LOSCFG_BASE_IPC_PERM
    mod->permType = permType;
#else
    (VOID)permType;
#endif
    (VOID)memset(entityList, 0, sizeof(EntityObj) * listLen);
    for (idx = 0; idx < listLen; idx++) {
        OsSinglyListInit(&entityList[idx].userSIdList);
    }
    mod->moduleEntityArr = entityList;
    mod->listSize = listLen;
    return LOS_OK;
}

VOID OsSIdListInit(VOID)
{
    (VOID)OsSIdBoxInit(NULL, NULL, g_kernelAllSId, LOSCFG_KERNEL_SID_LIMIT);
}

UINT32 OsSIdBoxInit(LOS_DL_LIST *sidOwnerList, LOS_DL_LIST *sidFreeList,
                    SIdObj *sIdArr, UINT32 sIdSize)
{
    (VOID)sidOwnerList;
    (VOID)sidFreeList;

    if ((sIdArr == NULL) || (sIdSize == 0)) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }
    (VOID)memset(sIdArr, 0, sizeof(SIdObj) * sIdSize);
    return LOS_OK;
}

UINT32 OsSIdValidate(UINT32 sId)
{
    UINT16 boxId = OS_GET_SID_BOXID(sId);

    if ((sId == 0) || (OS_GET_SID_TYPE(sId) >= LOS_SID_MOD_NUM)) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }
    if ((boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT) && (boxId != (UINT16)LOS_KERNEL_SID_HEAD)) {
        return LOS_ERRNO_SEC_INVALID_BOXID;
    }
    return LOS_OK;
}

UINT32 OsSIdOwnerCheck(UINT32 sId)
{
    UINT32 ret;
    const LosBoxCB *boxCB = OsGetCurBoxCB();
    UINT32 ownerBoxId = OS_GET_SID_BOXID(sId);

    ret = OsSIdValidate(sId);
    if (ret != LOS_OK) {
        return ret;
    }

    if ((OS_INT_INACTIVE) && (boxCB != NULL) && (ownerBoxId != boxCB->boxId)) {
        return LOS_ERRNO_SEC_PERM_DENIED;
    }

    return LOS_OK;
}

UINT32 OsSIdKernelResClaimCheck(UINT32 sId)
{
    if (OsSIdValidate(sId) != LOS_OK) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }
    if (OS_SID_BID_IS_KER(sId) && (OsGetCurBoxCB() != NULL)) {
        return LOS_ERRNO_SEC_PERM_DENIED;
    }
    return LOS_OK;
}

UINT32 OsSIdKernelResIntCheck(UINT32 sId)
{
    if (OS_INT_ACTIVE && (OS_GET_SID_BOXID(sId) != (UINT16)LOS_KERNEL_SID_HEAD)) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }
    return LOS_OK;
}

UINT32 OsSIdOwnerAndTypeCheck(UINT32 sId, UINT32 moduleType)
{
    UINT32 ret = OsSIdOwnerCheck(sId);
    if (ret != LOS_OK) {
        return ret;
    }
    if (moduleType != OS_GET_SID_TYPE(sId)) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }
    return LOS_OK;
}

UINT32 OsEntityOwnerCheck(const EntityObj *entityObj)
{
    const LosBoxCB *boxCB = OsGetCurBoxCB();

    if (entityObj == NULL) {
        return LOS_ERRNO_SEC_RESOURCE_NONE;
    }

    if ((OS_INT_INACTIVE) && (boxCB != NULL) &&
        (entityObj->owner != boxCB->boxId)) {
        return LOS_ERRNO_SEC_PERM_DENIED;
    }

    return LOS_OK;
}

UINT32 OsEntityOwnerCheckbySId(UINT32 sId)
{
    SIdObj *sIdObj = NULL;

    if (OsSIdObjGet(sId, &sIdObj) != LOS_OK) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }
    return OsEntityOwnerCheck(sIdObj->entity);
}

UINT32 OsEntityOwnerGetBySid(UINT32 sId)
{
    SIdObj *sIdObj = NULL;

    if (OsSIdObjGet(sId, &sIdObj) != LOS_OK) {
        return OS_INVALID;
    }
    if (sIdObj->entity == NULL) {
        return OS_INVALID;
    }
    return sIdObj->entity->owner;
}

/* callers hold the scheduler lock */

STATIC UINT32 OsSIdGetAutoIndex(VOID)
{
    STATIC UINT32 sIdAuto = 0;
    sIdAuto = ~(OS_AUTO_SID_BIT | OS_SID_BOXID_MASK | OS_SID_TYPE_MASK |
                OS_SID_ARRAY_MASK) & (sIdAuto + (UINT32)1);
    return sIdAuto;
}

STATIC SIdObj *OsSIdGetFreeSIdObj(UINT32 sIdBox, UINT32 *sIdArrIdx)
{
    SIdObj *sIdObj = NULL;
    const SIdObj *sIdPool = NULL;
    UINT32 sIdPoolSize;
    UINT32 i;

    if (sIdBox == (UINT32)LOS_KERNEL_SID_HEAD) {
        sIdPoolSize = LOSCFG_KERNEL_SID_LIMIT;
        sIdPool = g_kernelAllSId;
    } else {
        sIdPoolSize = g_boxCBArr[sIdBox].boxSIdPoolSize;
        sIdPool = g_boxCBArr[sIdBox].boxSIdPool;
    }
    if (sIdPool == NULL) {
        return NULL;
    }

    for (i = 0; i < sIdPoolSize; i++) {
        if (sIdPool[i].sId == 0) {
            sIdObj = (SIdObj *)&sIdPool[i];
            break;
        }
    }

    if (sIdObj == NULL) {
        return NULL;
    }

    (VOID)memset((VOID *)sIdObj, 0, sizeof(SIdObj));

    *sIdArrIdx = ((UINTPTR)sIdObj - (UINTPTR)sIdPool) / sizeof(SIdObj);
    *sIdArrIdx = (*sIdArrIdx << OS_SID_ARRAY_SHIFT) & OS_SID_ARRAY_MASK;

    return sIdObj;
}

STATIC SIdObj *OsSIdCreate(UINT32 type)
{
    UINT32 sIdBox, sIdType;
    SIdObj *sIdObj = NULL;
    const LosBoxCB *boxCB = OsGetCurBoxCB();
    UINT32 sIdArrIdx;

    if (boxCB == NULL) {
        sIdBox = (UINT32)LOS_KERNEL_SID_HEAD;
    } else {
        sIdBox = boxCB->boxId;
    }

    sIdObj = OsSIdGetFreeSIdObj(sIdBox, &sIdArrIdx);
    if (sIdObj == NULL) {
        return NULL;
    }

    sIdBox  = (sIdBox << OS_SID_BOX_SHIFT) & OS_SID_BOXID_MASK;
    sIdType = (type << OS_SID_TYPE_SHIFT) & OS_SID_TYPE_MASK;

    sIdObj->sId = OS_AUTO_SID_BIT | sIdBox | sIdType | sIdArrIdx | OsSIdGetAutoIndex();

    return sIdObj;
}

STATIC INLINE VOID OsSIdClear(SIdObj *sIdObj)
{
    (VOID)memset(sIdObj, 0, sizeof(SIdObj));
}

STATIC VOID OsSIdReset(SIdObj *sIdObj)
{
    if (OS_SL_LIST_FIRST(&sIdObj->ipcList) != NULL) {
        OsSinglyListDelete(&sIdObj->ipcList);
    }

    OsSIdClear(sIdObj);
}

UINT32 OsSIdObjGet(UINT32 sId, SIdObj **outSIdObj)
{
    UINT32 boxId;
    UINT32 sIdArr, sIdPoolSize;
    const SIdObj *sIdPool = NULL;

    if (OsSIdValidate(sId) != LOS_OK) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }

    boxId = OS_GET_SID_BOXID(sId);
    if (boxId == (UINT32)LOS_KERNEL_SID_HEAD) {
        sIdPool = g_kernelAllSId;
        sIdPoolSize = LOSCFG_KERNEL_SID_LIMIT;
    } else {
        if (!BOX_IS_INIT(g_boxCBArr[boxId].boxStatus)) {
            return LOS_ERRNO_SEC_INVALID_BOXID;
        }
        sIdPool = g_boxCBArr[boxId].boxSIdPool;
        sIdPoolSize = g_boxCBArr[boxId].boxSIdPoolSize;
    }

    sIdArr = OS_GET_SID_ARRIDX(sId);
    if ((sIdPool == NULL) || (sIdArr >= sIdPoolSize) || (sIdPool[sIdArr].sId != sId)) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }

    *outSIdObj = (SIdObj *)&sIdPool[sIdArr];
    return LOS_OK;
}

UINT32 OsSIdBind(UINT32 type, SIdObj *sIdObj, UINT32 dataCBIdx, VOID *dataCB)
{
    UINT16 boxId;
    EntityObj *entityArr = NULL;
    const SIdModule *module = NULL;

    if ((dataCB == NULL) || (sIdObj == NULL) || (sIdObj->entity != NULL)) {
        return LOS_NOK;
    }

    boxId = OS_GET_SID_BOXID(sIdObj->sId);
    module = OsSIdModListGet(type, boxId);
    if ((module == NULL) || (module->moduleEntityArr == NULL) ||
        (dataCBIdx >= module->listSize)) {
        return LOS_NOK;
    }

    entityArr = module->moduleEntityArr;
    if (entityArr[dataCBIdx].moduleData != NULL) {
        return LOS_NOK;
    }
    (VOID)memset(entityArr[dataCBIdx].regName, 0, sizeof(entityArr[dataCBIdx].regName));
    entityArr[dataCBIdx].owner = boxId;
    entityArr[dataCBIdx].moduleData = dataCB;
#ifdef LOSCFG_BASE_IPC_PERM
    (VOID)OsSIdObjSetPerm(&entityArr[dataCBIdx], boxId, module->permType);
#endif
    sIdObj->entity = &entityArr[dataCBIdx];
    OsSinglyListAdd(&entityArr[dataCBIdx].userSIdList, &sIdObj->ipcList);

    return LOS_OK;
}

UINT32 OsSIdGenObj(UINT32 type, UINT32 dataCBIdx, VOID *dataCB, UINT32 *sId)
{
    SIdObj *newSId = NULL;

    if ((sId == NULL) || OS_INT_ACTIVE) {
        return LOS_NOK;
    }

    newSId = OsSIdCreate(type);
    if (newSId == NULL) {
        return LOS_ERRNO_SEC_SIDLIST_FULL;
    }

    if (OsSIdBind(type, newSId, dataCBIdx, dataCB) != LOS_OK) {
        OsSIdReset(newSId);
        return LOS_ERRNO_SEC_INVALID_SIDMODULE;
    }

    *sId = newSId->sId;
    return LOS_OK;
}

STATIC UINT32 OsSIdRecycleByDel(SIdObj *sIdObj, UINT16 boxId, const VOID *boxCB)
{
    const EntityObj *entityObj = sIdObj->entity;
    (VOID)boxId;
    (VOID)boxCB;

    OsSIdRecycle(entityObj, NULL);
    return IS_CURRENT_BOX_RES;
}

UINT32 OsSIdRecycleByDestroy(SIdObj *sIdObj, UINT16 boxId, const VOID *boxCB)
{
    UINT32 type = OS_GET_SID_TYPE(sIdObj->sId);
    const EntityObj *entityObj = sIdObj->entity;
    const SIdModule *module = NULL;

    if (entityObj->owner != boxId) {
        OsSinglyListDelete(&sIdObj->ipcList);
        sIdObj->entity = NULL;
        OsSIdReset(sIdObj);
        return IS_OTHRE_BOX_RES;
    }

    module = OsSIdModListGet(type, entityObj->owner);
    if ((module != NULL) && (module->cbHdl.destroyCb != NULL)) {
        (VOID)module->cbHdl.destroyCb(boxCB, (const VOID *)entityObj, NULL);
    }
    return IS_CURRENT_BOX_RES;
}

VOID OsSIdObjDelDo(SIdObj *sIdObj, UINT16 boxId, const VOID *boxCB,
                          UINT32 (*recycleCb)(SIdObj *, UINT16, const VOID *))
{
    EntityObj *entityObj = NULL;

    if (sIdObj->entity == NULL) {
        OsSIdReset(sIdObj);
        return;
    }

    entityObj = sIdObj->entity;

    if ((recycleCb != NULL) && (recycleCb(sIdObj, boxId, boxCB) != IS_CURRENT_BOX_RES)) {
        return;
    }
    (VOID)memset(entityObj, 0, sizeof(EntityObj));
    OsSinglyListInit(&entityObj->userSIdList);
}

UINT32 OsSIdObjDel(UINT32 sId)
{
    UINT32 ret;
    SIdObj *sIdObj = NULL;

    ret = OsSIdObjGet(sId, &sIdObj);
    if (ret != LOS_OK) {
        return ret;
    }

    OsSIdObjDelDo(sIdObj, OS_GET_SID_BOXID(sIdObj->sId), NULL, OsSIdRecycleByDel);
    return LOS_OK;
}

UINT32 OsSIdGetDataCB(UINT32 sId, UINT32 moduleType, VOID **dataCB)
{
    UINT32 ret;
    SIdObj *sIdObj = NULL;
    const EntityObj *entityObj = NULL;

    if (dataCB == NULL) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }

    ret = OsSIdValidate(sId);
    if (ret != LOS_OK) {
        return ret;
    }

    if (OS_GET_SID_TYPE(sId) != moduleType) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }

    if (OsSIdObjGet(sId, &sIdObj) != LOS_OK) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }

    if (sIdObj->entity == NULL) {
        return LOS_ERRNO_SEC_RESOURCE_NONE;
    }

    entityObj = sIdObj->entity;
#ifdef LOSCFG_BASE_IPC_PERM
    {
        const LosTaskCB *curTaskCB = OsCurrTaskGet();
        if (!OS_INT_ACTIVE && (curTaskCB->boxCB != NULL) &&
            (OS_SID_IS_PERMITTED(entityObj, curTaskCB->boxCB->boxId) == 0)) {
            return LOS_ERRNO_SEC_PERM_DENIED;
        }
    }
#endif
    *dataCB = entityObj->moduleData;
    return LOS_OK;
}

UINT32 OsIpcSecIdNorm(UINT32 *handle, UINT32 sidType, UINT32 idOffset, UINT32 idWidth)
{
    VOID *dataCB = NULL;
    UINT32 intSave;
    UINT32 ret;

    if ((handle == NULL) || ((idWidth != sizeof(UINT16)) && (idWidth != sizeof(UINT32)))) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdGetDataCB(*handle, sidType, &dataCB);
    if ((ret == LOS_OK) && (dataCB != NULL)) {
        const UINT8 *field = (const UINT8 *)dataCB + idOffset;
        *handle = (idWidth == sizeof(UINT16)) ? (UINT32)(*(const UINT16 *)(const VOID *)field)
                                              : *(const UINT32 *)(const VOID *)field;
    }
    SCHEDULER_UNLOCK(intSave);

    return ret;
}

#ifdef LOSCFG_BASE_IPC_QUEUE
UINT32 OsQueueSecCreateOut(UINT32 *queueID, VOID *cb, VOID *queueMem,
                           LOS_DL_LIST *freeList, BOOL isStatic)
{
    LosQueueCB *queueCB = (LosQueueCB *)cb;
    UINT32 intSave;
    UINT32 ret;

    SCHEDULER_LOCK(intSave);
    ret = OsSIdGenObj((UINT32)LOS_SID_TYPE_QUE, queueCB->queueID, (VOID *)queueCB, queueID);
    if (ret != LOS_OK) {
        queueCB->queue = (UINT8 *)NULL;
        queueCB->queueName = (UINT8 *)NULL;
        queueCB->queueState = OS_QUEUE_UNUSED;
        LOS_ListTailInsert(freeList, &queueCB->readWriteList[OS_QUEUE_WRITE]);
    }
    SCHEDULER_UNLOCK(intSave);

    if ((ret != LOS_OK) && (isStatic == FALSE) && (queueMem != NULL)) {
        (VOID)LOS_MemFree(m_aucSysMem0, queueMem);
    }
    return ret;
}
#endif /* LOSCFG_BASE_IPC_QUEUE */

VOID OsSIdRecycle(const EntityObj *entityObj, VOID *recoverCB)
{
    SIdObj *sIdObj = NULL;
    (VOID)recoverCB;

    while (!OsSinglyListEmpty(&entityObj->userSIdList)) {
        sIdObj = OS_SL_LIST_ENTRY(OS_SL_LIST_FIRST(&entityObj->userSIdList), SIdObj, ipcList);
        OsSinglyListDelete(&sIdObj->ipcList);
        sIdObj->entity = NULL;
        OsSIdReset(sIdObj);
    }
}

UINT32 LOS_GenSId(UINT32 type)
{
    UINT32 intSave;
    UINT32 sId;
    SIdObj *sIdObj = NULL;

    if ((OS_INT_ACTIVE) || (type >= (UINT32)LOS_SID_MOD_NUM)) {
        return 0;
    }

    SCHEDULER_LOCK(intSave);
    sIdObj = OsSIdCreate(type);
    if (sIdObj == NULL) {
        SCHEDULER_UNLOCK(intSave);
        return 0;
    }
    sId = sIdObj->sId;
    SCHEDULER_UNLOCK(intSave);
    return sId;
}

UINT32 LOS_SIdDelete(UINT32 sId)
{
    UINT32 intSave, ret;
    SIdObj *sIdObj = NULL;

    ret = OsSIdOwnerCheck(sId);
    if (ret != LOS_OK) {
        return ret;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdObjGet(sId, &sIdObj);
    if (ret != LOS_OK) {
        goto OUT_UNLOCK;
    }

    if ((OS_SL_LIST_FIRST(&sIdObj->ipcList) != NULL) ||
        (sIdObj->entity != NULL)) {
        ret = LOS_ERRNO_SEC_INVALID_SID;
        goto OUT_UNLOCK;
    }

    OsSIdReset(sIdObj);
    ret = LOS_OK;
OUT_UNLOCK:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

LITE_OS_SEC_TEXT VOID OsSIdRegModuleHandle(UINT32 type, UINT16 boxId, const SIdModuleHandle *handle)
{
    SIdModule *module = NULL;

    if (type >= (UINT32)LOS_SID_MOD_NUM) {
        return;
    }

    module = OsSIdModListGet(type, boxId);
    (VOID)memcpy(&module->cbHdl, handle, sizeof(SIdModuleHandle));
}

#endif /* LOSCFG_BOX */
