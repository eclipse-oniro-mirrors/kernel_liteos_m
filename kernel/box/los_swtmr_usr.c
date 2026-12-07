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

#include "los_swtmr_usr_pri.h"
#include "los_box_pri.h"
#include "los_event_sid.h"
#include "los_interrupt.h"
#include "los_error.h"
#include "los_task_pri.h"
#include "los_sched_pri.h"
#include "los_memory.h"
#include "securec.h"

#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)

SwtmrBoxCtx g_swtmrBoxCtx[LOSCFG_BASE_BOX_MAX_LIMIT];

UINT32 OsSwtmrGetOwnerUsr(VOID)
{
    const LosBoxCB *boxCB = OsGetCurBoxCB();

    if (OS_INT_INACTIVE && (boxCB != NULL)) {
        if ((boxCB->boxId < LOSCFG_BASE_BOX_MAX_LIMIT) &&
            (g_swtmrBoxCtx[boxCB->boxId].cbArray != NULL)) {
            return (UINT32)boxCB->boxId;
        }
        return SWTMR_OWNER_INVALID;
    }
    return SWTMR_OWNER_DEFAULT;
}

/* Caller holds g_swtmrSpin. */
LosSwtmrCB *OsSwtmrFreeListGetUsr(UINT32 *owner)
{
    UINT32 own = OsSwtmrGetOwnerUsr();
    LosSwtmrCB *swtmr = NULL;
    SortLinkList *sortList = NULL;
    LOS_DL_LIST *freeList = (own == SWTMR_OWNER_KERNEL) ? &g_swtmrFreeList :
                            &g_swtmrBoxCtx[own].freeList;

    *owner = own;
    if ((own == SWTMR_OWNER_INVALID) || LOS_ListEmpty(freeList)) {
        return NULL;
    }

    sortList = LOS_DL_LIST_ENTRY(freeList->pstNext, SortLinkList, sortLinkNode);
    swtmr = LOS_DL_LIST_ENTRY(sortList, LosSwtmrCB, sortList);
    LOS_ListDelete(LOS_DL_LIST_FIRST(freeList));
    swtmr->owner = (UINT16)own;
    return swtmr;
}

/* Caller holds g_swtmrSpin. */
VOID OsSwtmrFreeListInsertUsr(LosSwtmrCB *swtmr)
{
    if ((swtmr->owner != SWTMR_OWNER_KERNEL) &&
        (swtmr->owner < LOSCFG_BASE_BOX_MAX_LIMIT)) {
        LOS_ListTailInsert(&g_swtmrBoxCtx[swtmr->owner].freeList,
                           &swtmr->sortList.sortLinkNode);
    } else {
        LOS_ListTailInsert(&g_swtmrFreeList, &swtmr->sortList.sortLinkNode);
    }
}

UINT32 OsSwtmrScanDeferUsr(LosSwtmrCB *swtmr)
{
    SwtmrBoxCtx *ctx = NULL;
    SwtmrHandlerItem *item = NULL;

    if ((swtmr->owner == SWTMR_OWNER_KERNEL) ||
        (swtmr->owner >= LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return LOS_NOK;
    }

    ctx = &g_swtmrBoxCtx[swtmr->owner];
    if ((ctx->swtmrQueue.freeCnt == 0) || (ctx->swtmrQueue.buf == NULL)) {
        return LOS_OK;
    }

    item = &((SwtmrHandlerItem *)(VOID *)ctx->swtmrQueue.buf)[ctx->swtmrQueue.tail];
    item->handler = swtmr->handler;
    item->arg = swtmr->arg;
    ctx->swtmrQueue.tail = (UINT16)((ctx->swtmrQueue.tail + 1) % ctx->swtmrQueue.len);
    ctx->swtmrQueue.freeCnt--;
    (VOID)LOS_TaskEventWrite(ctx->swtmrTaskId, LOS_SWTMR_EVENT_MASK);
    return LOS_OK;
}

UINT32 OsSwtmrHandlerItemGet(SwtmrHandlerItem *item)
{
    UINT32 intSave;
    const LosBoxCB *boxCB = OsGetCurBoxCB();

    SwtmrBoxCtx *ctx = NULL;
    BoxSwtmrQueue *queue = NULL;
    UINT32 ret = LOS_NOK;

    if ((OS_INT_ACTIVE) || (boxCB == NULL) ||
        (boxCB->boxId >= LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return LOS_NOK;
    }

    if (OS_CHECK_USER_OUTPUT(item) != LOS_OK) {
        return LOS_NOK;
    }

    ctx = &g_swtmrBoxCtx[boxCB->boxId];
    queue = &ctx->swtmrQueue;
    if (queue->buf == NULL) {
        return LOS_NOK;
    }

    intSave = LOS_IntLock();
    if (queue->freeCnt != queue->len) {
        (VOID)memcpy_s(item, sizeof(SwtmrHandlerItem),
                       &((const SwtmrHandlerItem *)(const VOID *)queue->buf)[queue->head],
                       sizeof(SwtmrHandlerItem));
        queue->head = (UINT16)((queue->head + 1) % queue->len);
        queue->freeCnt++;
        ret = LOS_OK;
    }
    LOS_IntRestore(intSave);
    return ret;
}

UINT32 OsSwtmrCreateCheckUsr(SWTMR_PROC_FUNC handler, UINT32 *swtmrId)
{
    if (OsGetCurBoxCB() == NULL) {
        return LOS_OK;
    }
    if ((OsCheckValidTextAddr((UINTPTR)handler, sizeof(UINTPTR)) != LOS_OK) ||
        (OS_CHECK_USER_OUTPUT(swtmrId) != LOS_OK)) {
        return LOS_NOK;
    }
    return LOS_OK;
}

UINT32 OsSwtmrUsrInit(VOID)
{
    UINT32 i;

    for (i = 0; i < LOSCFG_BASE_BOX_MAX_LIMIT; i++) {
        (VOID)memset_s(&g_swtmrBoxCtx[i], sizeof(SwtmrBoxCtx), 0, sizeof(SwtmrBoxCtx));
        LOS_ListInit(&g_swtmrBoxCtx[i].freeList);
        g_swtmrBoxCtx[i].swtmrTaskId = (UINT32)-1;
    }
    return LOS_OK;
}

UINT32 OsSwtmrUsrBoxInit(UINT16 boxId, LosSwtmrCB *swtmList, UINT32 listLen,
                         UINTPTR queueBuf, UINT32 queueLen)
{
    UINT32 i;
    SwtmrBoxCtx *ctx = NULL;

    if ((boxId >= LOSCFG_BASE_BOX_MAX_LIMIT) || (swtmList == NULL) || (listLen == 0) ||
        (queueBuf == (UINTPTR)0) || (queueLen == 0) || (queueLen > LOSCFG_BASE_CORE_SWTMR_LIMIT)) {
        return LOS_ERRNO_SWTMR_NO_MEMORY;
    }

    ctx = &g_swtmrBoxCtx[boxId];
    if (ctx->cbArray != NULL) {
        return LOS_ERRNO_SWTMR_STATUS_INVALID;
    }

    (VOID)memset_s((VOID *)swtmList, sizeof(LosSwtmrCB) * listLen, 0, sizeof(LosSwtmrCB) * listLen);
    ctx->cbArray = swtmList;
    ctx->cbArrayLen = listLen;
    ctx->swtmrQueue.buf = (UINTPTR *)(VOID *)queueBuf;
    ctx->swtmrQueue.len = (UINT16)queueLen;
    ctx->swtmrQueue.freeCnt = (UINT16)queueLen;
    LOS_ListInit(&ctx->freeList);
    for (i = 0; i < listLen; i++) {
        swtmList[i].timerId = i;
        swtmList[i].owner = boxId;
        LOS_ListTailInsert(&ctx->freeList, &swtmList[i].sortList.sortLinkNode);
    }
    return LOS_OK;
}

LosSwtmrCB *OsSwtmrFromIdUsr(UINT32 swtmrId)
{
    UINT16 boxId = (UINT16)(((swtmrId >> 16) & 0xFFFFU) - 1U);
    UINT32 idx = swtmrId & 0xFFFFU;
    const SwtmrBoxCtx *ctx = NULL;

    if (boxId >= LOSCFG_BASE_BOX_MAX_LIMIT) {
        return NULL;
    }
    ctx = &g_swtmrBoxCtx[boxId];
    if ((ctx->cbArray == NULL) || (idx >= ctx->cbArrayLen)) {
        return NULL;
    }
    if (ctx->cbArray[idx].owner != boxId) {
        return NULL;
    }
    return &ctx->cbArray[idx];
}

UINT32 OsSwtmrUsrTaskInitEx(UINT16 boxId, VOID *taskStack, UINT32 stackSize)
{
    LosBoxCB *boxCB = NULL;
    TSK_INIT_PARAM_S swtmrTask = {0};
    VOID *usrStack = NULL;
    BOOL stackType = STACK_TYPE_DYNAMIC;
    UINT32 swtmrTaskId;
    UINT32 ret;

    if ((boxId >= LOSCFG_BASE_BOX_MAX_LIMIT) ||
        (g_swtmrBoxCtx[boxId].cbArray == NULL)) {
        return LOS_ERRNO_SWTMR_TASK_CREATE_FAILED;
    }
    if (g_swtmrBoxCtx[boxId].swtmrTaskId != (UINT32)-1) {
        return LOS_ERRNO_SWTMR_INIT;
    }
    if (!OsBoxUserStackSizeValid(stackSize) || (stackSize < LOSCFG_BASE_CORE_TSK_MIN_STACK_SIZE) ||
        ((stackSize & (LOSCFG_STACK_POINT_ALIGN_SIZE - 1U)) != 0U)) {
        return LOS_ERRNO_SWTMR_TASK_CREATE_FAILED;
    }
    boxCB = &g_userBoxCBArr[boxId];
    if ((taskStack != NULL) &&
        ((((UINTPTR)taskStack & (LOSCFG_STACK_POINT_ALIGN_SIZE - 1U)) != 0U) ||
         ((UINTPTR)taskStack < boxCB->layout[0].boxDataStartAddr) ||
         ((UINTPTR)taskStack >= boxCB->layout[0].boxDataEndAddr) ||
         (stackSize > boxCB->layout[0].boxDataEndAddr - (UINTPTR)taskStack))) {
        return LOS_ERRNO_SWTMR_TASK_CREATE_FAILED;
    }

    if (taskStack == NULL) {
        usrStack = LOS_MemAlloc(boxCB->layout[0].boxMemPoolAddr, stackSize);
        if (usrStack == NULL) {
            return LOS_ERRNO_SWTMR_NO_MEMORY;
        }
    } else {
        usrStack = taskStack;
        stackType = STACK_TYPE_STATIC;
    }

    swtmrTask.pfnTaskEntry = (TSK_ENTRY_FUNC)BoxSwtmrTask;
    swtmrTask.uwStackSize = stackSize;
    swtmrTask.pcName = (CHAR *)g_usrSwtmrTaskName;
    swtmrTask.usTaskPrio = 0;

    ret = OsUsrTaskCreateOnly(&swtmrTaskId, &swtmrTask, usrStack, boxCB,
                              stackType);
    if (ret == LOS_OK) {
        ret = LOS_TaskResume(swtmrTaskId);
    }
    if (ret == LOS_OK) {
        g_swtmrBoxCtx[boxId].swtmrTaskId = swtmrTaskId;
    }
    return ret;
}

UINT32 OsSwtmrUsrTaskInit(UINT16 boxId, UINT32 stackSize)
{
    return OsSwtmrUsrTaskInitEx(boxId, NULL, stackSize);
}

UINT32 LOS_SwtmrUsrInit(VOID *taskStack, UINT32 stackSize)
{
    const LosBoxCB *boxCB = OsGetCurBoxCB();

    if (OS_INT_ACTIVE || (boxCB == NULL) || (boxCB->boxId >= LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return LOS_ERRNO_SWTMR_INVALID_BOXCB;
    }
    return OsSwtmrUsrTaskInitEx(boxCB->boxId, taskStack, stackSize);
}

VOID OsSwtmrDestroyUsr(VOID *boxCB)
{
    const LosBoxCB *box = (const LosBoxCB *)boxCB;
    SwtmrBoxCtx *ctx = NULL;
    UINT32 i;

    if ((box == NULL) || (box->boxId >= LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return;
    }

    ctx = &g_swtmrBoxCtx[box->boxId];
    if (ctx->cbArray == NULL) {
        return;
    }

    for (i = 0; i < ctx->cbArrayLen; i++) {
        LosSwtmrCB *swtmr = &ctx->cbArray[i];
        if (swtmr->state == OS_SWTMR_STATUS_TICKING) {
            OsSchedDeleteSortLink(&g_percpu[0].swtmrSortLink, &swtmr->sortList);
            swtmr->state = OS_SWTMR_STATUS_CREATED;
        }
        if (swtmr->state != OS_SWTMR_STATUS_UNUSED) {
            OsSwtmrFreeListInsertUsr(swtmr);
            swtmr->state = OS_SWTMR_STATUS_UNUSED;
        }
    }
    (VOID)memset_s(&ctx->swtmrQueue, sizeof(BoxSwtmrQueue), 0, sizeof(BoxSwtmrQueue));
    ctx->cbArray = NULL;
    ctx->cbArrayLen = 0;
    ctx->swtmrTaskId = (UINT32)-1;
}

#endif /* LOSCFG_BOX && LOSCFG_BASE_CORE_SWTMR */
