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

#include "los_perm_pri.h"
#include "los_task_pri.h"
#include "los_hwi_pri.h"

STATIC UINT32 OsSIdPermOperate(UINT32 sId, UINT32 boxId, BOOL isGrant)
{
    UINT32 ret;
    UINT32 intSave;
    SIdObj *sIdObjFound = NULL;
    const SIdModule *module = NULL;
    const LosTaskCB *taskCB = OsCurrTaskGet();

    if ((boxId >= KERNEL_BOX_LIMIT) ||
        ((OS_INT_INACTIVE) && (taskCB->boxCB != NULL) && (OS_GET_SID_BOXID(sId) == boxId))) {
        return LOS_ERRNO_SEC_INVALID_BOXID;
    }

    ret = OsSIdOwnerCheck(sId);
    if (ret != LOS_OK) {
        return ret;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdObjGet(sId, &sIdObjFound);
    if (ret != LOS_OK) {
        goto OUT;
    }

    ret = OsEntityOwnerCheck(sIdObjFound->entity);
    if (ret != LOS_OK) {
        goto OUT;
    }

    module = OsSIdModListGet(OS_GET_SID_TYPE(sId), sIdObjFound->entity->owner);
    if (module->permType != OS_MANAGED_RESOURCE) {
        ret = LOS_ERRNO_SEC_INVALID_PERM_OP;
        goto OUT;
    }

    if (isGrant) {
        OS_SID_GRANT(sIdObjFound->entity, boxId);
    } else {
        OS_SID_DEGRANT(sIdObjFound->entity, boxId);
    }
#ifdef LOSCFG_BASE_IPC_RECOVER
    OsSIdRecoverDo(sIdObjFound->sId, sIdObjFound->entity->regName);
#endif

    ret = LOS_OK;

OUT:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

UINT32 LOS_SIdGrant(UINT32 sId, UINT32 boxId)
{
    return OsSIdPermOperate(sId, boxId, TRUE);
}

UINT32 LOS_SIdDeGrant(UINT32 sId, UINT32 boxId)
{
    return OsSIdPermOperate(sId, boxId, FALSE);
}

UINT32 OsSIdGrantAll(UINT32 sId)
{
    UINT32 ret;
    UINT32 intSave;
    UINT32 permType;
    SIdObj *sIdObjFound = NULL;
    const SIdModule *module = NULL;

    ret = OsSIdOwnerCheck(sId);
    if (ret != LOS_OK) {
        return ret;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdObjGet(sId, &sIdObjFound);
    if (ret != LOS_OK) {
        goto OUT;
    }

    ret = OsEntityOwnerCheck(sIdObjFound->entity);
    if (ret != LOS_OK) {
        goto OUT;
    }

    module = OsSIdModListGet(OS_GET_SID_TYPE(sId), sIdObjFound->entity->owner);
    if (module == NULL) {
        ret = LOS_ERRNO_SEC_INVALID_SIDMODULE;
        goto OUT;
    }
    permType = module->permType;
    if (permType == OS_PUBLIC_RESOURCE) {
        goto OUT;
    } else if (permType == OS_PRIVATE_RESOURCE) {
        ret = LOS_ERRNO_SEC_INVALID_PERM_OP;
        goto OUT;
    } else {
        ;
    }

    (VOID)memset((VOID *)(sIdObjFound->entity->permList), 0xff, sizeof(sIdObjFound->entity->permList));
#ifdef LOSCFG_BASE_IPC_RECOVER
    OsSIdRecoverDo(sIdObjFound->sId, sIdObjFound->entity->regName);
#endif

    ret = LOS_OK;

OUT:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

UINT32 LOS_SIdCheckGranted(UINT32 sId)
{
    UINT32 ret;
    UINT32 intSave;
    UINT32 curBoxId;
    SIdObj *sIdObjFound = NULL;
    const LosTaskCB *taskCB = OsCurrTaskGet();

    ret = OsSIdValidate(sId);
    if (ret != LOS_OK) {
        return ret;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdObjGet(sId, &sIdObjFound);
    if (ret != LOS_OK) {
        goto OUT;
    }

    if (sIdObjFound->entity == NULL) {
        ret = LOS_ERRNO_SEC_RESOURCE_NONE;
        goto OUT;
    }

    if (OS_INT_ACTIVE || (taskCB->boxCB == NULL)) {
        goto OUT;
    }

    curBoxId = taskCB->boxCB->boxId;
    if (OS_SID_IS_PERMITTED(sIdObjFound->entity, curBoxId) != 0) {
        goto OUT;
    }
    ret = LOS_NOK;

OUT:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

UINT32 LOS_SIdCheckBoxGranted(UINT32 sId, UINT32 boxId)
{
    UINT32 ret;
    UINT32 intSave;
    SIdObj *sIdObjFound = NULL;

    if (boxId >= KERNEL_BOX_LIMIT) {
        return LOS_ERRNO_SEC_INVALID_BOXID;
    }
    ret = OsSIdOwnerCheck(sId);
    if (ret != LOS_OK) {
        return ret;
    }

    SCHEDULER_LOCK(intSave);
    ret = OsSIdObjGet(sId, &sIdObjFound);
    if (ret != LOS_OK) {
        goto OUT;
    }

    if (sIdObjFound->entity == NULL) {
        ret = LOS_ERRNO_SEC_RESOURCE_NONE;
        goto OUT;
    }

    if (OS_SID_IS_PERMITTED(sIdObjFound->entity, boxId) != 0) {
        goto OUT;
    }
    ret = LOS_NOK;

OUT:
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

UINT32 OsSIdObjSetPerm(EntityObj *entityObj, UINT16 boxId, UINT32 permType)
{
    if (entityObj == NULL) {
        return LOS_ERRNO_SEC_INVALID_SIDMODULE;
    }

    if (permType == OS_PUBLIC_RESOURCE) {
        (VOID)memset((VOID *)(entityObj->permList), 0xff, sizeof(entityObj->permList));
    } else {
        (VOID)memset((VOID *)(entityObj->permList), 0, sizeof(entityObj->permList));

        if (boxId != LOS_KERNEL_SID_HEAD) {
            OS_SID_GRANT(entityObj, boxId);
        }
    }

    return LOS_OK;
}
