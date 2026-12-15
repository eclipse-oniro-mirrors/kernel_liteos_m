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
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "los_shmem_pri.h"
#ifdef LOSCFG_ARCH_RISCV32
#include "arch/pmp_config.h"
#else
#include "arch/mpu.h"
#endif
#include "los_task_pri.h"
#include "los_sec_pri.h"
#include "los_hwi_pri.h"
#include "los_memory_pri.h"

#define SH_MEM_CLR_BIT_FLAG (UINT32)0
#define SH_MEM_SET_BIT_FLAG (UINT32)1
#define SH_MEM_CLR_BIT(val, id) ((UINT32)(val) & (~(UINT32)((UINT32)1 << (id))))
#define SH_MEM_SET_BIT(val, id) ((UINT32)(val) | ((UINT32)((UINT32)1 << (id))))

LITE_OS_SEC_BSS STATIC LOS_DL_LIST g_freeBoxShmList[LOSCFG_BASE_BOX_MAX_LIMIT];

STATIC UINT32 OsShmemResDestroy(const VOID *boxCB, const VOID *entityCB, VOID *recoverCB);
#ifdef LOSCFG_BASE_IPC_RECOVER
STATIC VOID OsShmemResRebind(VOID *entityCB, const VOID *recoverCB);
STATIC VOID OsShmemResInit(VOID *recoverCB, const VOID *data);
STATIC VOID OsShmemResRemove(VOID *recoverCB);
STATIC BOOL OsShmemHasRes(const VOID *recoverCB);
#endif

LITE_OS_SEC_TEXT STATIC UINT32 OsShMemCheckRunPerm(VOID)
{
    const LosBoxCB *boxCB = OsGetCurBoxCB();

    if (OS_INT_ACTIVE) {
        return LOS_ERRNO_SHMEM_IRQ_ILLEGAL;
    }

    if (boxCB == NULL) {
        return LOS_ERRNO_SHMEM_IN_KERNEL;
    }

    return LOS_OK;
}

LITE_OS_SEC_TEXT_INIT UINT32 OsShMemInit(EntityObj *entityList, LosShMemCB *smList, UINT32 listLen, UINT16 boxId)
{
    UINT32 idx;
    SIdModuleHandle handle;
    LosShMemCBPtr shmemCB = NULL;

    if ((entityList == NULL) || (smList == NULL) || (listLen == 0) || (boxId >= LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return LOS_ERRNO_SHMEM_INVALID_ADDR;
    }

    if (OsSIdModuleInit(LOS_SID_TYPE_SHM, OS_SHMEM_PERM_MODE, entityList, listLen, boxId) != LOS_OK) {
        return LOS_ERRNO_SHM_INIT_SID;
    }

    (VOID)memset(&handle, 0, sizeof(SIdModuleHandle));
    handle.destroyCb = OsShmemResDestroy;

#ifdef LOSCFG_BASE_IPC_RECOVER
    handle.rebindCb = OsShmemResRebind;
    handle.initCb   = OsShmemResInit;
    handle.removeCb = OsShmemResRemove;
    handle.hasResCb = OsShmemHasRes;
#endif
    OsSIdRegModuleHandle(LOS_SID_TYPE_SHM, boxId, &handle);

    for (idx = 0; idx < listLen; idx++) {
        shmemCB = smList + idx;
        shmemCB->shMemId = idx;
        LOS_ListTailInsert(&g_freeBoxShmList[boxId], &shmemCB->shmList);
    }

    return LOS_OK;
}

LITE_OS_SEC_TEXT_INIT UINT32 OsShMemListInit(UINT16 boxId)
{
    if (boxId >= LOSCFG_BASE_BOX_MAX_LIMIT) {
        return LOS_NOK;
    }
    LOS_ListInit(&g_freeBoxShmList[boxId]);
    return LOS_OK;
}

LITE_OS_SEC_TEXT STATIC VOID *OsShMemAlloc(UINT32 *shmSize)
{
    UINT32 alignShmSize;
    VOID *shmPtr = NULL;

    alignShmSize = SH_MEM_ALIGN(*shmSize);
    if (alignShmSize < *shmSize) {
        PRINT_ERR("Align overflows\n");
        return NULL;
    }

    shmPtr = LOS_MemAllocAlign((VOID *)g_boxLocalPool[OS_MEM_POOL_INDEX], alignShmSize,
        SH_MEM_ALLOC_ALIGN(alignShmSize));
    if (shmPtr == NULL) {
        PRINT_ERR("Mem alloc err\n");
        return shmPtr;
    }
    (VOID)memset(shmPtr, 0, alignShmSize);
    *shmSize = alignShmSize;

    return shmPtr;
}

LITE_OS_SEC_TEXT VOID OsGetShmFreeList(const LosBoxCB *boxCB, LOS_DL_LIST **freeList)
{
    *freeList = &g_freeBoxShmList[boxCB->boxId];
}

LITE_OS_SEC_TEXT VOID *LOS_ShmCreate(UINT32 *sId, UINT32 *shmSize)
{
    UINT32 intSave, newSId, tmpShmSize;
    VOID *shmPtr = NULL;
    LosShMemCBPtr createdShmCB = NULL;
    LOS_DL_LIST *freeShm = NULL;
    SIdObj *sIdObj = NULL;
    LOS_DL_LIST *freeList = NULL;

    if (OsShMemCheckRunPerm() != LOS_OK) {
        return NULL;
    }

    if (OsCheckValidDataAddr((UINTPTR)shmSize, sizeof(UINT32)) != LOS_OK) {
        return NULL;
    }

    if (OsCheckValidDataAddr((UINTPTR)sId, sizeof(UINT32)) != LOS_OK) {
        return NULL;
    }

    tmpShmSize = *shmSize;
    if (tmpShmSize == 0) {
        return NULL;
    }

    SCHEDULER_LOCK(intSave);
    newSId = *sId;
    if (OsSIdOwnerAndTypeCheck(newSId, LOS_SID_TYPE_SHM) == LOS_OK) {
        if (OsSIdObjGet(newSId, &sIdObj) != LOS_OK) {
            newSId = 0;
        }
    } else {
        newSId = 0;
    }

    OsGetShmFreeList(OsGetCurBoxCB(), &freeList);
    if (LOS_ListEmpty(freeList)) {
        goto UNLOCK_OUT;
    }
    freeShm = LOS_DL_LIST_FIRST(freeList);
    LOS_ListDelete(freeShm);
    createdShmCB = GET_SHM_LIST(freeShm);

    shmPtr = OsShMemAlloc(&tmpShmSize);
    if (shmPtr == NULL) {
        LOS_ListTailInsert(freeList, &createdShmCB->shmList);
        goto UNLOCK_OUT;
    }

    if (newSId == 0) {
        if (OsSIdGenObj(LOS_SID_TYPE_SHM, createdShmCB->shMemId, (VOID *)createdShmCB, &newSId) != LOS_OK) {
            LOS_ListTailInsert(freeList, &createdShmCB->shmList);
            (VOID)LOS_MemFree((VOID *)g_boxLocalPool[OS_MEM_POOL_INDEX], shmPtr);
            shmPtr = NULL;
            goto UNLOCK_OUT;
        }
    } else {
        if (OsSIdBind(LOS_SID_TYPE_SHM, sIdObj, createdShmCB->shMemId, (VOID *)createdShmCB) != LOS_OK) {
            LOS_ListTailInsert(freeList, &createdShmCB->shmList);
            (VOID)LOS_MemFree((VOID *)g_boxLocalPool[OS_MEM_POOL_INDEX], shmPtr);
            shmPtr = NULL;
            goto UNLOCK_OUT;
        }
    }

    *shmSize = tmpShmSize;
    LOS_ListInit(&createdShmCB->shmList);
    createdShmCB->shmSize = tmpShmSize;
    createdShmCB->shMem = shmPtr;
    *sId = newSId;

    OS_CHECK_REMAIN_RESOURCE(OsGetCurBoxCB(), RESOURCE_TYPE_SHM);

UNLOCK_OUT:
    SCHEDULER_UNLOCK(intSave);
    return shmPtr;
}

LITE_OS_SEC_TEXT VOID *LOS_ShmGet(UINT32 sId, UINT32 *shmSize)
{
    UINT32 intSave;
    LosShMemCBPtr shmCB = NULL;

    if (OsShMemCheckRunPerm() != LOS_OK) {
        return NULL;
    }

    if (OsCheckValidDataAddr((UINTPTR)shmSize, sizeof(UINT32)) != LOS_OK) {
        return NULL;
    }

    SCHEDULER_LOCK(intSave);
    if (OsSIdGetDataCB(sId, LOS_SID_TYPE_SHM, (VOID **)(&shmCB)) != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return NULL;
    }
    *shmSize = shmCB->shmSize;
    SCHEDULER_UNLOCK(intSave);
    return shmCB->shMem;
}

LITE_OS_SEC_TEXT STATIC UINT32 OsShMemSetAccessFlag(UINT32 sId, UINT32 accessFlag)
{
    LosShMemCBPtr shmCB = NULL;
    UINT32 intSave;
    UINT32 ret;
    UINT32 storeFlag;
    UINT32 boxId;
    const LosBoxCB *boxCB = OsGetCurBoxCB();

    SCHEDULER_LOCK(intSave);
    ret = OsSIdGetDataCB(sId, LOS_SID_TYPE_SHM, (VOID **)(&shmCB));
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }
    storeFlag = SH_MEM_GET_ACCESS_FLAG(shmCB->accessFlag);
    if (storeFlag == accessFlag) {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_SHMEM_SAME_WITH_SET;
    }

    if (accessFlag == LOS_SHM_ACCESS_ATTACH) {
        shmCB->accessFlag = SH_MEM_SET_ACCESS_FLAG(boxCB->boxId, accessFlag);
        SCHEDULER_UNLOCK(intSave);
        return LOS_OK;
    } else {
        if (storeFlag == SH_MEM_ACCESS_UNINT) {
            shmCB->accessFlag = accessFlag;
            SCHEDULER_UNLOCK(intSave);
            return LOS_OK;
        }
        boxId = SH_MEM_GET_BOXID(shmCB->accessFlag);
        if ((UINT16)boxId != boxCB->boxId) {
            SCHEDULER_UNLOCK(intSave);
            return LOS_ERRNO_SHMEM_INVALID_CALL;
        }
        shmCB->accessFlag = accessFlag;
    }
    SCHEDULER_UNLOCK(intSave);
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 LOS_ShmSetAccessFlag(UINT32 sId, UINT32 accessFlag)
{
    UINT32 ret = OsShMemCheckRunPerm();
    if (ret != LOS_OK) {
        return ret;
    }
    if ((accessFlag != LOS_SHM_ACCESS_ATTACH) && (accessFlag != LOS_SHM_ACCESS_DETACH)) {
        return LOS_ERRNO_SHMEM_INVALID_PARAM;
    }
    return OsShMemSetAccessFlag(sId, accessFlag);
}

LITE_OS_SEC_TEXT STATIC VOID OsShmSetAttachBitMap(UINT16 boxId, LosShMemCBPtr shmCB, UINT32 set)
{
    UINT32 idx;
    UINT32 bit;

    idx = boxId / SH_MEM_BITMAT_SIZE;
    bit = boxId % SH_MEM_BITMAT_SIZE;
    if (set == SH_MEM_SET_BIT_FLAG) {
        shmCB->attachBitMap[idx] = SH_MEM_SET_BIT(shmCB->attachBitMap[idx], bit);
    } else {
        shmCB->attachBitMap[idx] = SH_MEM_CLR_BIT(shmCB->attachBitMap[idx], bit);
    }
}

LITE_OS_SEC_TEXT UINT32 LOS_ShmAttach(UINT32 sId)
{
    LosShMemCBPtr shmCB = NULL;
    UINT32 intSave;
    UINT32 ret;
    LosTaskCB *runTask = OsCurrTaskGet();

    ret = OsShMemCheckRunPerm();
    if (ret != LOS_OK) {
        return ret;
    }

    if ((runTask->shmSId != sId) && (runTask->shmSId != 0)) {
        return LOS_ERRNO_SHMEM_IN_USING;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdGetDataCB(sId, LOS_SID_TYPE_SHM, (VOID **)(&shmCB));
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }
    OsShmSetAttachBitMap(runTask->boxCB->boxId, shmCB, SH_MEM_SET_BIT_FLAG);
    UINTPTR shmStartAddr = (UINTPTR)shmCB->shMem;
    UINTPTR shmEndAddr = shmStartAddr + shmCB->shmSize;
    runTask->shmStartAddr = shmStartAddr;
    runTask->shmEndAddr = shmEndAddr;
    runTask->shmSId = sId;
    OsSetShMemRegion(shmStartAddr, shmEndAddr);
    if ((LOS_DL_LIST_FIRST(&runTask->shmUseList) == NULL) &&
        (LOS_DL_LIST_LAST(&runTask->shmUseList) == NULL)) {
        LOS_ListTailInsert(&shmCB->shmList, &runTask->shmUseList);
    }
    SCHEDULER_UNLOCK(intSave);

    return LOS_OK;
}

LITE_OS_SEC_TEXT STATIC UINT32 OsDetachCheck(const LosTaskCB *task, UINT32 sid)
{
    const LosTaskCB *taskCB = NULL;
    const LOS_DL_LIST *list = &(task->boxCB->taskCBList);

    LOS_DL_LIST_FOR_EACH_ENTRY(taskCB, list, LosTaskCB, boxTaskList) {
        if (taskCB->shmSId == sid) {
            return LOS_NOK;
        }
    }
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 OsShmDetach(LosTaskCB *task)
{
    LosShMemCBPtr shmCB = NULL;
    UINT32 intSave;
    UINT32 ret;
    UINT32 sid;

    if ((task == NULL) || (task->boxCB == NULL)) {
        return LOS_ERRNO_SHMEM_INVALID_PARAM;
    }
    if (task->shmSId == 0) {
        return LOS_ERRNO_SHMEM_INVALID_CALL;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdGetDataCB(task->shmSId, LOS_SID_TYPE_SHM, (VOID **)(&shmCB));
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }
    sid = task->shmSId;
    task->shmSId = 0;
    task->shmStartAddr = 0;
    task->shmEndAddr = 0;
    if (OsDetachCheck(task, sid) == LOS_OK) {
        OsShmSetAttachBitMap(task->boxCB->boxId, shmCB, SH_MEM_CLR_BIT_FLAG);
    }

    LOS_ListDelete(&task->shmUseList);
    SCHEDULER_UNLOCK(intSave);

    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 LOS_ShmDetach(VOID)
{
    UINT32 intSave;
    UINT32 ret;
    LosTaskCB *runTask = OsCurrTaskGet();

    ret = OsShMemCheckRunPerm();
    if (ret != LOS_OK) {
        return ret;
    }

    ret = OsShmDetach(runTask);
    if (ret != LOS_OK) {
        return ret;
    }
    SCHEDULER_LOCK(intSave);
    OsResetShMemRegion();
    SCHEDULER_UNLOCK(intSave);

    return LOS_OK;
}

LITE_OS_SEC_TEXT STATIC UINT32 OsShmemResDestroy(const VOID *boxCB, const VOID *entityCB, VOID *recoverCB)
{
    LosTaskCB *rcvTask = NULL;
    const EntityObj *entityObj = (const EntityObj *)entityCB;
    LosShMemCBPtr shmCB = (LosShMemCBPtr)entityObj->moduleData;
    const LosBoxCB *boxTag = (const LosBoxCB *)boxCB;
#ifdef LOSCFG_BASE_IPC_RECOVER
    RecoverObj *recoverObj = (RecoverObj *)recoverCB;

    OsSIdRecycle(entityObj, recoverCB);

    if (recoverObj != NULL) {
        recoverObj->shmem.startAddr = (UINTPTR)shmCB->shMem;
        recoverObj->shmem.endAddr   = (UINTPTR)shmCB->shMem + shmCB->shmSize;
    }
#else
    (VOID)recoverCB;
    OsSIdRecycle(entityObj, NULL);
#endif
    while (!LOS_ListEmpty(&shmCB->shmList)) {
        rcvTask = LOS_DL_LIST_ENTRY(LOS_DL_LIST_FIRST(&shmCB->shmList), LosTaskCB, shmUseList);
        LOS_ListDelete(&rcvTask->shmUseList);
        rcvTask->shmStartAddr = 0;
        rcvTask->shmEndAddr   = 0;
#ifdef LOSCFG_BASE_IPC_RECOVER
        if (((rcvTask->boxCB == NULL) || (rcvTask->boxCB->boxId != boxTag->boxId)) && (recoverObj != NULL)) {
            LOS_ListTailInsert(&recoverObj->shmem.taskList, &rcvTask->shmUseList);
        } else
#endif
        {
            rcvTask->shmSId = 0;
        }
    }

    OsShmSetAttachBitMap(boxTag->boxId, shmCB, SH_MEM_CLR_BIT_FLAG);
    (VOID)memset(shmCB->shMem, 0, shmCB->shmSize);
    shmCB->shMem = NULL;
    shmCB->shmSize = 0;
    shmCB->accessFlag = SH_MEM_ACCESS_UNINT;
    OsResetShMemRegion();
    LOS_ListTailInsert(&g_freeBoxShmList[boxTag->boxId], &shmCB->shmList);
    return OS_SID_RES_DESTROYED;
}

#ifdef LOSCFG_BASE_IPC_RECOVER
LITE_OS_SEC_TEXT STATIC VOID OsShmemResRebind(VOID *entityCB, const VOID *recoverCB)
{
    BOOL addrChanged = FALSE;
    LosShMemCBPtr shmCB = NULL;
    LosTaskCB *rcvTask = NULL;
    LosTaskCB *rcvTaskNext = NULL;
    SIdObj *sIdObj = NULL;
    SIdObj *sIdObjNext = NULL;
    EntityObj *entityObj = (EntityObj *)entityCB;
    const RecoverObj *recoverObj = (const RecoverObj *)recoverCB;

    if (recoverObj == NULL) {
        return;
    }

    shmCB = (LosShMemCBPtr)entityObj->moduleData;
    if ((recoverObj->shmem.startAddr != (UINTPTR)shmCB->shMem) || \
        (recoverObj->shmem.endAddr != ((UINTPTR)shmCB->shMem + shmCB->shmSize))) {
        addrChanged = TRUE;
    }

    if (OsSinglyListEmpty(&recoverObj->sIdList) == FALSE) {
        OS_SL_LIST_FOR_EACH_ENTRY_SAFE(sIdObj, sIdObjNext, &recoverObj->sIdList, SIdObj, ipcList) {
#ifdef LOSCFG_BASE_IPC_PERM
            if ((OS_GET_SID_BOXID(sIdObj->sId) != LOS_KERNEL_SID_HEAD) && \
                (OS_SID_IS_PERMITTED(entityObj, OS_GET_SID_BOXID(sIdObj->sId)) == 0)) {
                continue;
            }
#endif
            OsSinglyListDelete(&sIdObj->ipcList);

            sIdObj->flags &= ~OS_SID_FLAGS_RECOVER;
            if (addrChanged == TRUE) {
                sIdObj->flags |= OS_SID_FLAGS_RESOURCE_CHANGED;
            }
            sIdObj->entity = entityObj;
            OsSinglyListAdd(&entityObj->userSIdList, &sIdObj->ipcList);
        }
    }

    if (LOS_ListEmpty(&recoverObj->shmem.taskList) == FALSE) {
        LOS_DL_LIST_FOR_EACH_ENTRY_SAFE(rcvTask, rcvTaskNext, \
                &recoverObj->shmem.taskList, LosTaskCB, shmUseList) {
#ifdef LOSCFG_BASE_IPC_PERM
            if ((rcvTask->boxCB != NULL) &&
                (OS_SID_IS_PERMITTED(entityObj, rcvTask->boxCB->boxId) == 0)) {
                continue;
            }
#endif
            LOS_ListDelete(&rcvTask->shmUseList);

            rcvTask->shmStartAddr = (UINTPTR)shmCB->shMem;
            rcvTask->shmEndAddr   = (UINTPTR)shmCB->shMem + shmCB->shmSize;
            OsShmSetAttachBitMap(rcvTask->boxCB->boxId, shmCB, SH_MEM_SET_BIT_FLAG);
            LOS_ListTailInsert(&shmCB->shmList, &rcvTask->shmUseList);
        }
    }
}

LITE_OS_SEC_TEXT STATIC VOID OsShmemResInit(VOID *recoverCB, const VOID *data)
{
    RecoverObj *recoverObj = (RecoverObj *)recoverCB;
    (VOID)data;
    recoverObj->shmem.startAddr = 0;
    recoverObj->shmem.endAddr = 0;
    LOS_ListInit(&recoverObj->shmem.taskList);
}

LITE_OS_SEC_TEXT STATIC VOID OsShmemResRemove(VOID *recoverCB)
{
    LosTaskCB *rcvTask = NULL;
    const RecoverObj *recoverObj = (const RecoverObj *)recoverCB;
    while (!LOS_ListEmpty(&recoverObj->shmem.taskList)) {
        rcvTask = LOS_DL_LIST_ENTRY(LOS_DL_LIST_FIRST(&recoverObj->shmem.taskList), \
            LosTaskCB, shmUseList);
        LOS_ListDelete(&rcvTask->shmUseList);
        rcvTask->shmSId = 0;
        rcvTask->shmStartAddr = 0;
        rcvTask->shmEndAddr = 0;
    }
}

LITE_OS_SEC_TEXT STATIC BOOL OsShmemHasRes(const VOID *recoverCB)
{
    const RecoverObj *recoverObj = (const RecoverObj *)recoverCB;
    return !LOS_ListEmpty(&recoverObj->shmem.taskList);
}
#endif /* LOSCFG_BASE_IPC_RECOVER */

LITE_OS_SEC_TEXT STATIC UINT32 OsShmUsingCheck(const LosShMemCB *shmCB)
{
    UINT32 idx = 0;
    if ((shmCB->accessFlag != LOS_SHM_ACCESS_DETACH) && (shmCB->accessFlag != SH_MEM_ACCESS_UNINT)) {
        return LOS_ERRNO_SHMEM_IN_USING;
    }
    while (idx < SH_MEM_BITMAP_SIZE) {
        if (shmCB->attachBitMap[idx] != 0) {
            return LOS_ERRNO_SHMEM_IN_USING;
        }
        idx++;
    }

    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 LOS_ShmDelete(UINT32 sId)
{
    UINT32 intSave;
    UINT32 ret;
    LosShMemCBPtr shmCB = NULL;

    ret = OsShMemCheckRunPerm();
    if (ret != LOS_OK) {
        return ret;
    }

    ret = OsSIdOwnerAndTypeCheck(sId, LOS_SID_TYPE_SHM);
    if (ret != LOS_OK) {
        return ret;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsEntityOwnerCheckbySId(sId);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    ret = OsSIdGetDataCB(sId, LOS_SID_TYPE_SHM, (VOID **)(&shmCB));
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    ret = OsShmUsingCheck(shmCB);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }

    (VOID)memset(shmCB->shMem, 0, shmCB->shmSize);
    if (LOS_MemFree((VOID *)g_boxLocalPool[OS_MEM_POOL_INDEX], shmCB->shMem) != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_SHMEM_FREE_ERR;
    }

    shmCB->shMem = NULL;
    shmCB->shmSize = 0;
    shmCB->accessFlag = SH_MEM_ACCESS_UNINT;
    LOS_ListTailInsert(&g_freeBoxShmList[OS_GET_SID_BOXID(sId)], &shmCB->shmList);
    ret = OsSIdObjDel(sId);
    if (ret != LOS_OK) {
        ret = LOS_ERRNO_SHM_DEL_SID_OBJ;
    }
    SCHEDULER_UNLOCK(intSave);

    return ret;
}
