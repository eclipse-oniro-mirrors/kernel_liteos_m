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

#include "los_mux_pri.h"
#include "los_mux_debug_pri.h"
#include "los_box_pri.h"
#include "los_task_pri.h"
#include "los_interrupt.h"
#include "los_sched_pri.h"
#include "securec.h"

#if (LOSCFG_BASE_IPC_MUX == 1) && defined(LOSCFG_BOX)

STATIC VOID OsMuxInitInternal(LOS_DL_LIST *freeList, LosMuxCB *muxList, UINT32 listLen)
{
    UINT32 index;
    LosMuxCB *muxNode = NULL;

    for (index = 0; index < listLen; index++) {
        muxNode = muxList + index;
        muxNode->muxCount = 0;
        muxNode->muxStat = LOS_UNUSED;
        muxNode->owner = NULL;
        muxNode->priority = 0;
        LOS_ListInit(&muxNode->muxList);
        /* muxId carries the pool index until create binds the sId */
        muxNode->muxId = index;
        LOS_ListTailInsert(freeList, &muxNode->muxList);
    }
}

LITE_OS_SEC_TEXT_INIT UINT32 OsBoxMuxInit(EntityObj *entityList, LosMuxCB *muxList,
                                          UINT32 listLen, UINT16 boxId)
{
    if ((entityList == NULL) || (muxList == NULL) || (listLen == 0) ||
        (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT)) {
        return LOS_ERRNO_MUX_INVALID;
    }

    if (OsSIdModuleInit(LOS_SID_TYPE_MUX, 0, entityList, listLen, boxId) != LOS_OK) {
        return LOS_ERRNO_SEC_INVALID_SIDMODULE;
    }

    OsMuxInitInternal(&g_boxFreeMuxList[boxId], muxList, listLen);
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 OsBoxMuxListInit(UINT16 boxId)
{
    if (boxId >= (UINT16)LOSCFG_BASE_BOX_MAX_LIMIT) {
        return LOS_NOK;
    }
    LOS_ListInit(&g_boxFreeMuxList[boxId]);
    return LOS_OK;
}

LITE_OS_SEC_TEXT VOID OsGetMuxFreeList(const LosBoxCB *boxCB, LOS_DL_LIST **freeList)
{
    *freeList = ((OS_INT_ACTIVE || (boxCB == NULL)) ? &g_unusedMuxList :
                 &g_boxFreeMuxList[boxCB->boxId]);
}

/* caller holds the scheduler lock */
LITE_OS_SEC_TEXT UINT32 OsMuxGetCB(UINT32 sId, LosMuxCB **muxCreated)
{
    UINT32 ret;
    LosMuxCB *muxCB = NULL;

    ret = OsSIdGetDataCB(sId, LOS_SID_TYPE_MUX, (VOID **)&muxCB);
    if (ret != LOS_OK) {
        return ret;
    }
    if (muxCB->muxStat == LOS_UNUSED) {
        return LOS_ERRNO_MUX_INVALID;
    }
    *muxCreated = muxCB;
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 OsMuxCreate(UINT32 *sId, UINT32 attr)
{
    UINT32 intSave;
    UINT32 ret;
    UINT32 newSId;
    LOS_DL_LIST *freeList = NULL;
    LosMuxCB *muxCreated = NULL;

    (VOID)attr;

    if (sId == NULL) {
        return LOS_ERRNO_MUX_PTR_NULL;
    }
    if (OS_CHECK_USER_OUTPUT(sId) != LOS_OK) {
        return LOS_ERRNO_MUX_PTR_NULL;
    }
    if (OS_INT_ACTIVE) {
        return LOS_ERRNO_MUX_INVALID;
    }

    SCHEDULER_LOCK(intSave);
    OsGetMuxFreeList(OsGetCurBoxCB(), &freeList);
    if (LOS_ListEmpty(freeList)) {
        SCHEDULER_UNLOCK(intSave);
        OsMutexCheckHook();
        return LOS_ERRNO_MUX_ALL_BUSY;
    }

    {
        LOS_DL_LIST *unusedMux = LOS_DL_LIST_FIRST(freeList);
        LOS_ListDelete(unusedMux);
        muxCreated = LOS_DL_LIST_ENTRY(unusedMux, LosMuxCB, muxList);
    }
    muxCreated->muxCount = 0;
    muxCreated->muxStat = LOS_USED;
    muxCreated->owner = NULL;
    muxCreated->priority = 0;
#ifdef LOSCFG_BOX
    muxCreated->muxAttr.value = attr;
#endif
    LOS_ListInit(&muxCreated->muxList);

    ret = OsSIdGenObj(LOS_SID_TYPE_MUX, muxCreated->muxId, (VOID *)muxCreated, &newSId);
    if (ret != LOS_OK) {
        muxCreated->muxStat = LOS_UNUSED;
        LOS_ListTailInsert(freeList, &muxCreated->muxList);
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_MUX_ALL_BUSY;
    }
    muxCreated->muxId = newSId;
    SCHEDULER_UNLOCK(intSave);

    OsMuxDbgUpdateHook(muxCreated->muxId, OsCurrTaskGet()->taskEntry);
    *sId = newSId;
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 OsMuxGetCBLocked(UINT32 sId, LosMuxCB **muxCreated)
{
    UINT32 intSave;
    UINT32 ret;

    SCHEDULER_LOCK(intSave);
    ret = OsMuxGetCB(sId, muxCreated);
    SCHEDULER_UNLOCK(intSave);

    return ret;
}

LITE_OS_SEC_TEXT UINT32 LOS_MuxHeld(UINT32 sId)
{
    UINT32 intSave;
    UINT32 ret;
    UINT32 held;
    LosMuxCB *muxCB = NULL;

    SCHEDULER_LOCK(intSave);
    ret = OsMuxGetCB(sId, &muxCB);
    held = ((ret == LOS_OK) && (muxCB->owner != NULL)) ? 1U : 0U;
    SCHEDULER_UNLOCK(intSave);
    return held;
}

STATIC MuxAttr g_posixMuxAttr[LOSCFG_BASE_IPC_MUX_LIMIT];

LITE_OS_SEC_TEXT UINT32 OsMuxSetAttr(UINT32 sId, UINT32 proType, UINT32 propValue)
{
    UINT32 ret = LOS_OK;
    UINT32 intSave;
    LosMuxCB *muxCB = NULL;
    MuxAttr *muxAttr = NULL;
    UINT32 idx = OS_GET_SID_ARRIDX(sId);

    SCHEDULER_LOCK(intSave);
    ret = OsSIdGetDataCB(sId, (UINT32)LOS_SID_TYPE_MUX, (VOID **)(UINTPTR)(&muxCB));
    if (ret != LOS_OK) {
        goto OUT;
    }
    if (idx >= (UINT32)LOSCFG_BASE_IPC_MUX_LIMIT) {
        ret = LOS_ERRNO_MUX_INVAL_ATTR;
        goto OUT;
    }

    muxAttr = &g_posixMuxAttr[idx];
    switch (proType) {
        case OS_MUX_PROP_MUX_PRIO:
            if (propValue > LOS_TASK_PRIORITY_LOWEST) {
                ret = LOS_ERRNO_MUX_INVAL_ATTR;
                goto OUT;
            }
            muxAttr->prioceiling = (UINT8)propValue;
            break;
        case OS_MUX_PROP_MUX_TYPE:
            if (propValue >= (UINT32)MUX_TYPE_VAL_MAX) {
                ret = LOS_ERRNO_MUX_INVAL_ATTR;
                goto OUT;
            }
            muxAttr->type = (UINT8)propValue;
            break;
        case OS_MUX_PROP_MUX_PROTOCOL:
            if (propValue >= (UINT32)MUX_PROT_VAL_MAX) {
                ret = LOS_ERRNO_MUX_INVAL_ATTR;
                goto OUT;
            }
            muxAttr->protocol = (UINT8)propValue;
            break;
        default:
            ret = LOS_ERRNO_MUX_INVAL_ATTR;
            break;
    }
OUT:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

#endif /* (LOSCFG_BASE_IPC_MUX == 1) && LOSCFG_BOX */
