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

#include "los_sem_pri.h"
#include "los_sem_debug_pri.h"
#include "los_box_pri.h"
#include "los_task_pri.h"
#include "los_interrupt.h"
#include "los_sched_pri.h"
#include "los_sec_pri.h"
#include "securec.h"

#if (LOSCFG_BASE_IPC_SEM == 1) && defined(LOSCFG_BOX)

STATIC VOID OsSemInitInternal(LOS_DL_LIST *freeList, LosSemCB *semList, UINT32 listLen)
{
    UINT32 index;
    LosSemCB *semNode = NULL;

    for (index = 0; index < listLen; index++) {
        semNode = semList + index;
        semNode->semStat = LOS_UNUSED;
        semNode->semCount = 0;
        semNode->semType = OS_SEM_COUNTING;
        LOS_ListInit(&semNode->semList);
/* semId carries the pool index until create binds the sId */
        semNode->semId = index;
        LOS_ListTailInsert(freeList, &semNode->semList);
    }
}

LITE_OS_SEC_TEXT_INIT UINT32 OsBoxSemInit(EntityObj *entityList, LosSemCB *semList,
                                          UINT32 listLen, UINT16 boxId)
{
    if ((entityList == NULL) || (semList == NULL) || (listLen == 0) ||
        (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return LOS_ERRNO_SEM_INVALID;
    }

    if (OsSIdModuleInit(LOS_SID_TYPE_SEM, 0, entityList, listLen, boxId) != LOS_OK) {
        return LOS_ERRNO_SEC_INVALID_SIDMODULE;
    }

    OsSemInitInternal(&g_boxFreeSemList[boxId], semList, listLen);
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 OsBoxSemListInit(UINT16 boxId)
{
    if (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT) {
        return LOS_NOK;
    }
    LOS_ListInit(&g_boxFreeSemList[boxId]);
    return LOS_OK;
}

LITE_OS_SEC_TEXT VOID OsGetSemFreeList(const LosBoxCB *boxCB, LOS_DL_LIST **freeList)
{
    *freeList = ((OS_INT_ACTIVE || (boxCB == NULL)) ? &g_unusedSemList :
                 &g_boxFreeSemList[boxCB->boxId]);
}

/* caller holds the scheduler lock */
LITE_OS_SEC_TEXT UINT32 OsSemGetCB(UINT32 sId, LosSemCB **semCreated)
{
    UINT32 ret;
    LosSemCB *semCB = NULL;

    ret = OsSIdGetDataCB(sId, LOS_SID_TYPE_SEM, (VOID **)&semCB);
    if (ret != LOS_OK) {
        return ret;
    }
    if (semCB->semStat == LOS_UNUSED) {
        return LOS_ERRNO_SEM_INVALID;
    }
    *semCreated = semCB;
    return LOS_OK;
}

LITE_OS_SEC_TEXT_INIT UINT32 OsSemCreateInternal(UINT16 count, UINT32 *semHandle, UINT8 isBinary)
{
    UINT32 intSave;
    UINT32 ret;
    UINT32 newSId;
    LOS_DL_LIST *freeList = NULL;
    LosSemCB *semCreated = NULL;

    if (semHandle == NULL) {
        return LOS_ERRNO_SEM_PTR_NULL;
    }
    if (OsCheckValidDataAddr((UINTPTR)semHandle, sizeof(UINT32)) != LOS_OK) {
        return LOS_ERRNO_SEM_PTR_NULL;
    }
    if (count > ((isBinary == OS_SEM_BINARY) ? OS_SEM_BINARY_COUNT_MAX : LOS_SEM_COUNT_MAX)) {
        return LOS_ERRNO_SEM_OVERFLOW;
    }

    SCHEDULER_LOCK(intSave);

    OsGetSemFreeList(OsGetCurBoxCB(), &freeList);
    if (LOS_ListEmpty(freeList)) {
        SCHEDULER_UNLOCK(intSave);
        OsSemInfoGetFullDataHook();
        return LOS_ERRNO_SEM_ALL_BUSY;
    }

    {
        LOS_DL_LIST *unusedSem = LOS_DL_LIST_FIRST(freeList);
        LOS_ListDelete(unusedSem);
        semCreated = GET_SEM_LIST(unusedSem);
    }
    semCreated->semStat = LOS_USED;
    semCreated->semType = isBinary;
    semCreated->semCount = count;
    LOS_ListInit(&semCreated->semList);

    ret = OsSIdGenObj(LOS_SID_TYPE_SEM, semCreated->semId, (VOID *)semCreated, &newSId);
    if (ret != LOS_OK) {
        semCreated->semStat = LOS_UNUSED;
        LOS_ListTailInsert(freeList, &semCreated->semList);
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_SEM_ALL_BUSY;
    }
    semCreated->semId = newSId;
    SCHEDULER_UNLOCK(intSave);

    OsSemDbgUpdateHook(semCreated->semId, OsCurrTaskGet()->taskEntry, count);
    *semHandle = newSId;
    return LOS_OK;
}

#endif /* (LOSCFG_BASE_IPC_SEM == 1) && LOSCFG_BOX */
