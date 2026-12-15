/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and in binary forms, with or without modification,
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
#include "los_hwi.h"
#include "los_interrupt.h"
#include "los_task_pri.h"
#include "los_memory.h"
#include "los_ld_elflib.h"
#include "los_ld_type_pri.h"
#include "los_ld_macro_pri.h"
#include "los_ld_commlib_pri.h"
#include "los_ld_modulelib_pri.h"
#include "los_ld_dllib_pri.h"
#include "los_memprot.h"
#include "asm/memmap_config.h"

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE

LITE_OS_SEC_BSS BoxDlInfo g_kernelDlInfo = {
#ifndef LOSCFG_DYNLOAD_SPLIT_LOAD
    .bgRegionStart = DYNLOAD_KERNEL_DATA_START,
    .bgRegionSize = DYNLOAD_KERNEL_DATA_SIZE,
#else
    .bgCodeStart = DYNLOAD_KERNEL_TEXT_START,
    .bgCodeSize = DYNLOAD_KERNEL_TEXT_SIZE,
    .bgDataStart = DYNLOAD_KERNEL_DATA_START,
    .bgDataSize = DYNLOAD_KERNEL_DATA_SIZE,
#endif
};

STATIC INLINE BoxDlInfo *DlMpuOwnerGet(LosTaskCB *runTask)
{
    if ((runTask != NULL) && (runTask->boxCB != NULL)) {
        return &((LosBoxCB *)runTask->boxCB)->dlInfo;
    }
    return &g_kernelDlInfo;
}

LITE_OS_SEC_TEXT_MINOR VOID LD_UpdateDlStatus(UINT32 status)
{
    UINT32 intSave = LOS_IntLock();
    DlMpuOwnerGet(OsCurrTaskGet())->status = (UINT8)status;
    LOS_IntRestore(intSave);
}

STATIC BOOL LD_UpperBoundCheck(UINTPTR address, UINTPTR len)
{
    return ((address + len) < address);
}

STATIC UINT32 LD_CheckCfg(const BoxDlInfo *dlInfo, const LD_MEM_CFG_S *cfg)
{
    LD_MEM_CFG_S memCfg;
    const LD_MEM_CFG_S *pCfg = cfg;
    UINT32 idx;
#ifndef LOSCFG_DYNLOAD_SPLIT_LOAD
    UINTPTR bgEnd;
#endif

    if (cfg == NULL) {
        return LOS_OK;
    }
    if (!OS_IN_KER_STATE) {
        if (OsCopyFromUser(&memCfg, (const VOID *)cfg, sizeof(LD_MEM_CFG_S)) != LOS_OK) {
            return LOS_NOK;
        }
        pCfg = &memCfg;
    }
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
    if ((dlInfo->bgCodeStart == 0) || (dlInfo->bgDataStart == 0)) {
        return LOS_OK;
    }
    if (pCfg->regionList[0].type != LD_MEM_TYPE_ALL) {
        for (idx = 0; (idx < LD_MEM_TYPE_MAX) && (idx < pCfg->regionNum); idx++) {
            UINTPTR rgnStart = (pCfg->regionList[idx].type == LD_MEM_TYPE_TEXT) ?
                               dlInfo->bgCodeStart : dlInfo->bgDataStart;
            UINTPTR rgnSize = (pCfg->regionList[idx].type == LD_MEM_TYPE_TEXT) ?
                              (UINTPTR)dlInfo->bgCodeSize : (UINTPTR)dlInfo->bgDataSize;
            if ((pCfg->regionList[idx].size == 0) ||
                LD_UpperBoundCheck(pCfg->regionList[idx].address, pCfg->regionList[idx].size) ||
                (pCfg->regionList[idx].address < rgnStart) ||
                ((pCfg->regionList[idx].address + pCfg->regionList[idx].size) > (rgnStart + rgnSize))) {
                PRINT_ERR("the cfg area exceeds the split region.\n");
                return LOS_NOK;
            }
        }
        return LOS_OK;
    }
    return LOS_NOK;
#else
    if ((dlInfo->bgRegionStart == 0) || (dlInfo->bgRegionSize == 0)) {
        return LOS_OK;
    }
    if (LD_UpperBoundCheck(dlInfo->bgRegionStart, dlInfo->bgRegionSize)) {
        return LOS_NOK;
    }
    bgEnd = dlInfo->bgRegionStart + dlInfo->bgRegionSize;
    for (idx = 0; (idx < LD_MEM_TYPE_MAX) && (idx < pCfg->regionNum); idx++) {
        if ((pCfg->regionList[idx].address < dlInfo->bgRegionStart) ||
            LD_UpperBoundCheck(pCfg->regionList[idx].address, pCfg->regionList[idx].size) ||
            ((pCfg->regionList[idx].address + pCfg->regionList[idx].size) > bgEnd)) {
            PRINT_ERR("the cfg area exceeds the background area.");
            return LOS_NOK;
        }
    }
    return LOS_OK;
#endif /* LOSCFG_DYNLOAD_SPLIT_LOAD */
}

/* NOT_LOADED: both off; LOADING: both RW over bg; LOADED: code RX / data RW */
STATIC UINT32 LD_MemprotConfigByDlInfo(const BoxDlInfo *dlInfo)
{
    if (dlInfo->status == DL_STATUS_NOT_LOADED) {
        ArchDlRegionConfig(CODE, 0, 0, DL_PERM_RW);
        ArchDlRegionConfig(DATA, 0, 0, DL_PERM_RW);
        return LOS_OK;
    } else if (dlInfo->status == DL_STATUS_LOADING) {
#ifndef LOSCFG_DYNLOAD_SPLIT_LOAD
        ArchDlRegionConfig(CODE, dlInfo->bgRegionStart, dlInfo->bgRegionSize, DL_PERM_RW);
        ArchDlRegionConfig(DATA, dlInfo->bgRegionStart, dlInfo->bgRegionSize, DL_PERM_RW);
#else
        ArchDlRegionConfig(CODE, dlInfo->bgCodeStart, dlInfo->bgCodeSize, DL_PERM_RW);
        ArchDlRegionConfig(DATA, dlInfo->bgDataStart, dlInfo->bgDataSize, DL_PERM_RW);
#endif
        return LOS_OK;
    }

    ArchDlRegionConfig(CODE, dlInfo->codeStart, dlInfo->codeSize, DL_PERM_RX);
    ArchDlRegionConfig(DATA, dlInfo->dataStart, dlInfo->dataSize, DL_PERM_RW);

    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR UINT32 LD_BoxDlInfoPrepare(const LD_MEM_CFG_S *cfg)
{
    LosTaskCB *runTask = OsCurrTaskGet();
    BoxDlInfo *dlInfo = DlMpuOwnerGet(runTask);
    UINT32 intSave;
    UINT32 ret;

    if ((runTask == NULL) || (OS_INT_ACTIVE)) {
        return LOS_ERRNO_LD_MEM_PROT_PREP_FAILED;
    }
    if (dlInfo->status != DL_STATUS_NOT_LOADED) {
        return LOS_ERRNO_LD_PREPARE_FAILD;
    }
    if (LD_CheckCfg(dlInfo, cfg) == LOS_NOK) {
        return LOS_ERRNO_LD_PREPARE_FAILD;
    }

    intSave = LOS_IntLock();

    dlInfo->status = DL_STATUS_LOADING;
    ret = LD_MemprotConfigByDlInfo(dlInfo);
    if (ret != LOS_OK) {
        dlInfo->status = DL_STATUS_NOT_LOADED;
    }

    LOS_IntRestore(intSave);

    return ret;
}

STATIC UINT32 CheckLoadRegion(const DynModuleInfo *moduleHandle, UINTPTR rangeStart, UINTPTR rangeEnd)
{
    UINTPTR codeEnd = moduleHandle->codeSegmentsAddr + moduleHandle->codeSegmentsSize;
    UINTPTR dataEnd = moduleHandle->dataSegmentsAddr + moduleHandle->dataSegmentsSize;

    if (LD_UpperBoundCheck(moduleHandle->codeSegmentsAddr, moduleHandle->codeSegmentsSize) ||
        LD_UpperBoundCheck(moduleHandle->dataSegmentsAddr, moduleHandle->dataSegmentsSize)) {
        return LOS_NOK;
    }
    if ((moduleHandle->codeSegmentsAddr >= rangeStart) && (codeEnd <= rangeEnd) &&
        (moduleHandle->dataSegmentsAddr >= rangeStart) && (dataEnd <= rangeEnd)) {
        return LOS_OK;
    }
    return LOS_NOK;
}

STATIC UINT32 OsCheckValidDlAddr(const DynModuleInfo *moduleHandle)
{
    LosTaskCB *runTask = OsCurrTaskGet();
    BoxDlInfo *info;
    VOID *pool;
    UINTPTR poolStart;
    UINTPTR poolEnd;

    if ((moduleHandle == NULL) || OS_IN_KER_STATE) {
        return LOS_OK;
    }
    if ((runTask == NULL) || (runTask->boxCB == NULL)) {
        return LOS_OK;
    }
    pool = g_dynloadHeap[GET_MEM_POOL_ID];
    poolStart = (UINTPTR)pool;
    poolEnd = poolStart + ((pool != NULL) ? LOS_MemPoolSizeGet(pool) : 0U);
    info = &((LosBoxCB *)runTask->boxCB)->dlInfo;
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
    UINTPTR codeEnd = moduleHandle->codeSegmentsAddr + moduleHandle->codeSegmentsSize;
    UINTPTR dataEnd = moduleHandle->dataSegmentsAddr + moduleHandle->dataSegmentsSize;

    if (LD_UpperBoundCheck(moduleHandle->codeSegmentsAddr, moduleHandle->codeSegmentsSize) ||
        LD_UpperBoundCheck(moduleHandle->dataSegmentsAddr, moduleHandle->dataSegmentsSize)) {
        return LOS_NOK;
    }
#ifdef LOSCFG_DYNLOAD_XIP
    if ((moduleHandle->codeSegmentsAddr >= (UINTPTR)COMMON_FLASH_BASE) &&
        (codeEnd <= (UINTPTR)(COMMON_FLASH_BASE + COMMON_FLASH_SIZE)) &&
        (moduleHandle->dataSegmentsAddr >= info->bgDataStart) &&
        (dataEnd <= info->bgDataStart + info->bgDataSize)) {
        return LOS_OK;
    }
#else
    if ((moduleHandle->codeSegmentsAddr >= info->bgCodeStart) && (codeEnd <= info->bgCodeStart + info->bgCodeSize) &&
        (moduleHandle->dataSegmentsAddr >= info->bgDataStart) && (dataEnd <= info->bgDataStart + info->bgDataSize)) {
        return LOS_OK;
    }
#endif
    if (CheckLoadRegion(moduleHandle, poolStart, poolEnd) == LOS_OK) {
        return LOS_OK;
    }
    return LOS_NOK;
#else
    if (LD_UpperBoundCheck(info->bgRegionStart, info->bgRegionSize)) {
        return LOS_NOK;
    }
    if ((CheckLoadRegion(moduleHandle, info->bgRegionStart,
                         info->bgRegionStart + info->bgRegionSize) != LOS_OK) &&
        (CheckLoadRegion(moduleHandle, poolStart, poolEnd) != LOS_OK)) {
        return LOS_NOK;
    }
    return LOS_OK;
#endif
}

STATIC UINT32 DlRegionAlign(DynModuleInfo *moduleHandle)
{
    BoxDlInfo *dlInfo = DlMpuOwnerGet(OsCurrTaskGet());
    UINTPTR alignStart;
    UINT32 alignSize;
    UINT32 ret;

    if (moduleHandle == NULL) {
        return LOS_ERRNO_LD_INVALID_ARG;
    }

    if ((moduleHandle->codeSegmentsAddr >= (UINTPTR)COMMON_FLASH_BASE) &&
        (moduleHandle->codeSegmentsAddr < (UINTPTR)(COMMON_FLASH_BASE + COMMON_FLASH_SIZE))) {
        dlInfo->codeStart = 0;
        dlInfo->codeSize = 0;
    } else {
        ret = ArchDlRegionAlign(moduleHandle->codeSegmentsAddr, (UINT32)moduleHandle->codeSegmentsSize,
                                &alignStart, &alignSize);
        if (ret == LOS_OK) {
            dlInfo->codeStart = alignStart;
            dlInfo->codeSize = alignSize;
        } else {
            goto END;
        }
    }

    ret = ArchDlRegionAlign(moduleHandle->dataSegmentsAddr, (UINT32)moduleHandle->dataSegmentsSize,
                            &alignStart, &alignSize);
    if (ret == LOS_OK) {
        dlInfo->dataStart = alignStart;
        dlInfo->dataSize = alignSize;
    } else {
        goto END;
    }

END:
    return ret;
}

LITE_OS_SEC_TEXT_MINOR UINT32 ArchDynloadFinish(DynModuleInfo *moduleHandle)
{
    BoxDlInfo *dlInfo = DlMpuOwnerGet(OsCurrTaskGet());
    UINT32 intSave;

    if (moduleHandle == NULL) {
        return LOS_ERRNO_LD_INVALID_ARG;
    }

    if (DlRegionAlign(moduleHandle) != LOS_OK) {
        return LOS_ERRNO_LD_SEG_ALIGN_MISMATCH;
    }
    if (OsCheckValidDlAddr(moduleHandle) != LOS_OK) {
        PRINT_ERR("addr check failed\n");
        return LOS_ERRNO_LD_CFG_ADDR_ALIGN_FAILED;
    }

    intSave = LOS_IntLock();

    LD_FlushDCache(moduleHandle->codeSegmentsAddr,
                   moduleHandle->codeSegmentsAddr + moduleHandle->codeSegmentsSize);
    LD_FlushDCache(moduleHandle->dataSegmentsAddr,
                   moduleHandle->dataSegmentsAddr + moduleHandle->dataSegmentsSize);
    LD_FlushICache();

    dlInfo->moduleHandle = moduleHandle;
    dlInfo->status = DL_STATUS_LOADED;
    (VOID)LD_MemprotConfigByDlInfo(dlInfo);

    LOS_IntRestore(intSave);

    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR VOID LD_BoxMemProtReset(DynModuleInfo *moduleHandle)
{
    UINT32 poolId = GET_MEM_POOL_ID;
    BoxDlInfo *ownerDl = GET_DL_INFO(poolId);
    UINT32 intSave;

    if ((moduleHandle == NULL) || (ownerDl->moduleHandle != moduleHandle)) {
        return;
    }

    intSave = LOS_IntLock();
    ownerDl->moduleHandle = NULL;
    ownerDl->codeStart = 0;
    ownerDl->codeSize = 0;
    ownerDl->dataStart = 0;
    ownerDl->dataSize = 0;
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
    ownerDl->gotBase = 0;
#endif
    ownerDl->status = DL_STATUS_NOT_LOADED;
    (VOID)LD_MemprotConfigByDlInfo(ownerDl);
    LOS_IntRestore(intSave);
}

STATIC UINT32 g_dlMemProtLastOwner = (UINT32)-1;

LITE_OS_SEC_TEXT_MINOR VOID OsDlMemProtSwitch(VOID)
{
    UINT32 owner = GET_MEM_POOL_ID;
    BoxDlInfo *ownerDl;
    UINT32 intSave = LOS_IntLock();

    if (owner == g_dlMemProtLastOwner) {
        LOS_IntRestore(intSave);
        return;
    }
    ownerDl = GET_DL_INFO(owner);
    (VOID)LD_MemprotConfigByDlInfo(ownerDl);
    g_dlMemProtLastOwner = owner;
    LOS_IntRestore(intSave);
}

#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
/* Loader-side: record the module's GOT base into the current BoxDlInfo. */
LITE_OS_SEC_TEXT_MINOR VOID LD_DlGotBaseSet(UINTPTR gotBase)
{
    BoxDlInfo *dlInfo = DlMpuOwnerGet(OsCurrTaskGet());
    UINT32 intSave = LOS_IntLock();

    dlInfo->gotBase = gotBase;
    LOS_IntRestore(intSave);
}

LITE_OS_SEC_TEXT_MINOR UINTPTR LD_DlGotBaseGet(VOID)
{
    return DlMpuOwnerGet(OsCurrTaskGet())->gotBase;
}

/* Unload path: drop the world's GOT base (r9 goes stale; next load re-arms). */
LITE_OS_SEC_TEXT_MINOR VOID LD_DlGotBaseClear(VOID)
{
    BoxDlInfo *dlInfo = DlMpuOwnerGet(OsCurrTaskGet());
    UINT32 intSave = LOS_IntLock();

    dlInfo->gotBase = 0;
    LOS_IntRestore(intSave);
}
#endif

#endif /* LOSCFG_DYNLOAD_MEM_PROT_ENABLE */
