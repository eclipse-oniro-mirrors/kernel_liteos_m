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

#include "los_queue_pri.h"
#include "los_box_pri.h"
#include "los_interrupt.h"
#include "los_sec_pri.h"
#include "los_task_base.h"
#include "securec.h"

#if (LOSCFG_BASE_IPC_QUEUE == 1) && defined(LOSCFG_BOX)

/* queueID stays the in-pool index */
STATIC VOID OsQueueInitInternal(LOS_DL_LIST *freeList, LosQueueCB *queList, UINT32 listLen)
{
    UINT32 index;

    for (index = 0; index < listLen; index++) {
        LosQueueCB *queNode = queList + index;
        queNode->queueID = (UINT16)index;
        queNode->queueState = OS_QUEUE_UNUSED;
        LOS_ListInit(&queNode->readWriteList[OS_QUEUE_READ]);
        LOS_ListInit(&queNode->readWriteList[OS_QUEUE_WRITE]);
        LOS_ListInit(&queNode->memList);
        LOS_ListTailInsert(freeList, &queNode->readWriteList[OS_QUEUE_WRITE]);
    }
}

LITE_OS_SEC_TEXT_INIT UINT32 OsBoxQueueInit(EntityObj *entityList, LosQueueCB *queList,
                                            UINT32 listLen, UINT16 boxId)
{
    if ((entityList == NULL) || (queList == NULL) || (listLen == 0) ||
        (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return LOS_ERRNO_QUEUE_INVALID;
    }

    if (OsSIdModuleInit(LOS_SID_TYPE_QUE, 0, entityList, listLen, boxId) != LOS_OK) {
        return LOS_ERRNO_SEC_INVALID_SIDMODULE;
    }

    OsQueueInitInternal(&g_boxFreeQueueList[boxId], queList, listLen);
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 OsBoxQueueListInit(UINT16 boxId)
{
    if (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT) {
        return LOS_NOK;
    }
    LOS_ListInit(&g_boxFreeQueueList[boxId]);
    return LOS_OK;
}

LITE_OS_SEC_TEXT VOID OsGetQueueFreeList(UINTPTR boxCB, LOS_DL_LIST **freeList)
{
    *freeList = ((OS_INT_ACTIVE || (boxCB == (UINTPTR)NULL)) ?
                (&g_freeQueueList) : (&g_boxFreeQueueList[((LosBoxCB *)boxCB)->boxId]));
}

/* sId must be pre-generated; message memory is caller-provided */
LITE_OS_SEC_TEXT UINT32 LOS_QueueCreateWithSId(UINT16 len, UINT32 sId, UINT32 flags,
                                               UINT16 maxMsgSize, UINT8 *queueMem, UINT16 memSize)
{
    UINT32 ret;
    UINT32 intSave;
    LosQueueCB *queueCB = NULL;
    SIdObj *sIdObj = NULL;
    LOS_DL_LIST *freeList = NULL;
    LOS_DL_LIST *unusedQueue = NULL;
    UINT16 msgSize;
    (VOID)flags;

    if (OS_INT_ACTIVE) {
        return LOS_ERRNO_QUEUE_CALLED_INTERR;
    }
    if (queueMem == NULL) {
        return LOS_ERRNO_QUEUE_CREAT_PTR_NULL;
    }
    if (maxMsgSize > (OS_NULL_SHORT - sizeof(UINT32))) {
        return LOS_ERRNO_QUEUE_SIZE_TOO_BIG;
    }
    if ((len == 0) || (maxMsgSize == 0)) {
        return LOS_ERRNO_QUEUE_PARA_ISZERO;
    }
    msgSize = maxMsgSize + (UINT16)sizeof(UINT32);
    if ((memSize / msgSize) < len) {
        return LOS_ERRNO_QUEUE_CREATE_NO_MEMORY;
    }

    if (OsSIdOwnerAndTypeCheck(sId, LOS_SID_TYPE_QUE) != LOS_OK) {
        return LOS_ERRNO_SEC_INVALID_SID;
    }

    ret = OsSIdKernelResIntCheck(sId);
    if (ret != LOS_OK) {
        return ret;
    }

    SCHEDULER_LOCK(intSave);
    if (OsSIdObjGet(sId, &sIdObj) != LOS_OK) {
        ret = LOS_ERRNO_SEC_INVALID_SID;
        goto OUT_UNLOCK;
    }

    OsGetQueueFreeList(OS_SID_BID_IS_KER(sId) ?
                       (UINTPTR)NULL : (UINTPTR)(&g_boxCBArr[OS_GET_SID_BOXID(sId)]),
                       &freeList);
    if (LOS_ListEmpty(freeList)) {
        ret = LOS_ERRNO_QUEUE_CB_UNAVAILABLE;
        goto OUT_UNLOCK;
    }
    unusedQueue = LOS_DL_LIST_FIRST(freeList);
    LOS_ListDelete(unusedQueue);
    queueCB = GET_QUEUE_LIST(unusedQueue);

    queueCB->queueLen = len;
    queueCB->queueSize = msgSize;
    queueCB->queue = queueMem;
    queueCB->queueState = OS_QUEUE_INUSED;
    queueCB->queueMemType = OS_QUEUE_ALLOC_STATIC;
    queueCB->readWriteableCnt[OS_QUEUE_READ] = 0;
    queueCB->readWriteableCnt[OS_QUEUE_WRITE] = len;
    queueCB->queueHead = 0;
    queueCB->queueTail = 0;
    LOS_ListInit(&queueCB->readWriteList[OS_QUEUE_READ]);
    LOS_ListInit(&queueCB->readWriteList[OS_QUEUE_WRITE]);
    LOS_ListInit(&queueCB->memList);

    ret = OsSIdBind((UINT32)LOS_SID_TYPE_QUE, sIdObj, queueCB->queueID, (VOID *)queueCB);
    if (ret != LOS_OK) {
        queueCB->queue = (UINT8 *)NULL;
        queueCB->queueState = OS_QUEUE_UNUSED;
        LOS_ListTailInsert(freeList, &queueCB->readWriteList[OS_QUEUE_WRITE]);
        ret = LOS_ERRNO_QUEUE_GEN_SID_OBJ;
    }

OUT_UNLOCK:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

STATIC UINT32 OsQueueInfoExport(UINT32 taskNum, const LosQueueCB *queueCB,
                                QUEUE_HEAD_INFO_S *queueInfo, UINT32 length)
{
    UINT32 intSave;
    UINT32 ret = LOS_OK;
    UINT32 taskId = 0;
    const LosTaskCB *tskCB = NULL;

    if (OS_INT_ACTIVE) {
        return LOS_ERRNO_QUEUE_CALLED_INTERR;
    }

    SCHEDULER_LOCK(intSave);

    if ((queueCB->queueState & OS_QUEUE_UNUSED) != 0) {
        ret = LOS_ERRNO_QUEUE_NOT_CREATE;
        goto OUT_UNLOCK;
    }
    (VOID)memset_s((VOID *)queueInfo, length, 0, length);
    queueInfo->uwQueueID = queueCB->queueID;
    queueInfo->usQueueLen = queueCB->queueLen;
    queueInfo->usQueueSize = queueCB->queueSize;
    queueInfo->usQueueHead = queueCB->queueHead;
    queueInfo->usQueueTail = queueCB->queueTail;
    queueInfo->usReadableCnt = queueCB->readWriteableCnt[OS_QUEUE_READ];
    queueInfo->usWritableCnt = queueCB->readWriteableCnt[OS_QUEUE_WRITE];

    LOS_DL_LIST_FOR_EACH_ENTRY(tskCB, &queueCB->readWriteList[OS_QUEUE_READ], LosTaskCB, pendList) {
        taskId = tskCB->taskId;
        if (taskNum > taskId) {
            queueInfo->usWaitTask[GET_READ_ARRAY_IDX(taskId, taskNum)] |= (UINT32)GET_ARRAY_BIT(taskId);
        }
    }

    LOS_DL_LIST_FOR_EACH_ENTRY(tskCB, &queueCB->readWriteList[OS_QUEUE_WRITE], LosTaskCB, pendList) {
        taskId = tskCB->taskId;
        if (taskNum > taskId) {
            queueInfo->usWaitTask[GET_WRITE_ARRAY_IDX(taskId, taskNum)] |= (UINT32)GET_ARRAY_BIT(taskId);
        }
    }

    LOS_DL_LIST_FOR_EACH_ENTRY(tskCB, &queueCB->memList, LosTaskCB, pendList) {
        taskId = tskCB->taskId;
        if (taskNum > taskId) {
            queueInfo->usWaitTask[GET_MEM_ARRAY_IDX(taskId, taskNum)] |= (UINT32)GET_ARRAY_BIT(taskId);
        }
    }

OUT_UNLOCK:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

/* the buffer must be QUEUE_ALL_INFO_SIZE(taskNum) bytes or larger */
LITE_OS_SEC_TEXT_MINOR UINT32 LOS_QueueInfoAllGet(UINT32 sId, UINT32 taskNum,
                                                  QUEUE_HEAD_INFO_S *queueInfo, UINT32 length)
{
    UINT32 ret;
    UINT32 intSave;
    LosQueueCB *queueCB = NULL;

    if (queueInfo == NULL) {
        return LOS_ERRNO_QUEUE_INVALID_ADDR;
    }

    if (QUEUE_ALL_INFO_SIZE(taskNum) > length) {
        return LOS_ERRNO_QUEUE_INFO_SIZE_TOO_SMALL;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdGetDataCB(sId, (UINT32)LOS_SID_TYPE_QUE, (VOID **)&queueCB);
    if (ret != LOS_OK) {
        SCHEDULER_UNLOCK(intSave);
        return ret;
    }
    SCHEDULER_UNLOCK(intSave);

    return OsQueueInfoExport(taskNum, queueCB, queueInfo, length);
}

#endif /* (LOSCFG_BASE_IPC_QUEUE == 1) && defined(LOSCFG_BOX) */
