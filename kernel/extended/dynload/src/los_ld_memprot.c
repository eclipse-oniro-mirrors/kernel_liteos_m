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
#include "los_hwi.h"                    /* LOS_IntLock / LOS_IntRestore */
#include "los_interrupt.h"              /* OS_INT_ACTIVE */
#include "los_task_pri.h"                /* OsCurrTaskGet / LosTaskCB */
#include "los_memory.h"                 /* LOS_MemPoolSizeGet */
#include "los_ld_elflib.h"              /* LD_MEM_CFG_S / LOS_ERRNO_LD_* */
#include "los_ld_type_pri.h"            /* DynModuleInfo / g_dynloadHeap */
#include "los_ld_macro_pri.h"           /* GET_MEM_POOL_ID / GET_DL_INFO (-> los_box_pri.h) */
#include "los_ld_commlib_pri.h"          /* LD_Flush* wrappers */
#include "los_ld_modulelib_pri.h"        /* LD_BoxMemProtReset decl */
#include "los_ld_dllib_pri.h"            /* LD_BoxDlInfoPrepare / LD_UpdateDlStatus / ArchDynloadFinish decls */
#include "los_memprot.h"                 /* ArchDlRegionConfig / ArchDlRegionAlign / DlPermType */

#if defined(LOSCFG_BOX) && defined(LOSCFG_KERNEL_DYNLOAD)

/* the kernel owner's dlInfo; each box owner's lives in its LosBoxCB.dlInfo */
LITE_OS_SEC_BSS BoxDlInfo g_kernelDlInfo;

/*
 * Current owner's dlInfo: a box task -> its box's dlInfo, a kernel task (or
 * no task) -> g_kernelDlInfo.
 */
STATIC INLINE BoxDlInfo *DlMpuOwnerGet(LosTaskCB *runTask)
{
    if ((runTask != NULL) && (runTask->boxCB != NULL)) {
        return &((LosBoxCB *)runTask->boxCB)->dlInfo;
    }
    return &g_kernelDlInfo;
}

/* status bookkeeping of the CURRENT owner (the loader error path resets it);
 * the byte store is guarded so a task switch never samples a half-updated owner */
LITE_OS_SEC_TEXT_MINOR VOID LD_UpdateDlStatus(UINT32 status)
{
    UINT32 intSave = LOS_IntLock();
    DlMpuOwnerGet(OsCurrTaskGet())->status = (UINT8)status;
    LOS_IntRestore(intSave);
}

/* TRUE when address + len would wrap around the address space's upper
 * bound (UINTPTR_MAX is not defined in the kernel's type layer) */
STATIC BOOL LD_UpperBoundCheck(UINTPTR address, UINTPTR len)
{
    return ((address + len) < address);
}

/*
 * Validate the caller-supplied load configuration of this owner: every
 * region of the cfg must fall inside the owner's planned-load background
 * window. No window configured (0/0) = unrestricted for now; the kernel
 * owner is trusted. The cfg may come from box user memory, so it is copied
 * in first outside the kernel state.
 */
STATIC UINT32 LD_CheckCfg(const BoxDlInfo *dlInfo, const LD_MEM_CFG_S *cfg)
{
    LD_MEM_CFG_S memCfg;
    const LD_MEM_CFG_S *pCfg = cfg;
    UINTPTR bgEnd;
    UINT32 idx;

    if (cfg == NULL) {
        return LOS_OK;   /* heap whole-load: nothing to validate */
    }
    if (!OS_IN_KER_STATE) {
        if (OsCopyFromUser(&memCfg, (const VOID *)cfg, sizeof(LD_MEM_CFG_S)) != LOS_OK) {
            return LOS_NOK;
        }
        pCfg = &memCfg;
    }
    if ((dlInfo->bgRegionStart == 0) || (dlInfo->bgRegionSize == 0)) {
        return LOS_OK;   /* no background window configured */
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
}

/*
 * Program both protection regions of the owner per its status: NOT_LOADED
 * switches both regions off; anything else arms the loading permission
 * (code and data both RW), LOADED arms code RX (data stays RW in both
 * cases). The status itself is NOT touched here - the lifecycle transitions
 * live in Prepare / Finish / Reset.
 */
STATIC UINT32 LD_MemprotConfigByDlInfo(const BoxDlInfo *dlInfo)
{
    UINT32 codePerm;

    if (dlInfo->status == DL_STATUS_NOT_LOADED) {
        ArchDlRegionConfig(CODE, 0, 0, DL_PERM_RW);
        ArchDlRegionConfig(DATA, 0, 0, DL_PERM_RW);
        return LOS_OK;
    }
    codePerm = (dlInfo->status == DL_STATUS_LOADED) ? DL_PERM_RX : DL_PERM_RW;

    ArchDlRegionConfig(CODE, dlInfo->codeStart, dlInfo->codeSize, codePerm);
    ArchDlRegionConfig(DATA, dlInfo->dataStart, dlInfo->dataSize, DL_PERM_RW);

    return LOS_OK;
}

/*
 * Load entry (called from LD_DynLoadModule): task context only; the one
 * SO per owner rule doubles as the duplicate-load guard (any status other
 * than NOT_LOADED rejects the load); on success the owner is marked LOADING.
 * Region programming goes through the arch interface - with no ranges
 * registered yet both regions stay disabled during the load (the loader
 * writes through the background map; box heaps are XN for user mode, which
 * already guards against executing half-written code).
 */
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

#if defined(LOSCFG_DYNLOAD_DYN_FROM_MEM_STATIC) || defined(LOSCFG_DYNLOAD_DYN_FROM_FS_STATIC)
/* both spans of the module inside [rangeStart, rangeEnd) ? (LOS_OK if so) */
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

/*
 * Post-load validity check for a box task: the module's code/data spans
 * must fall inside the owner's planned-load background window (if one is
 * configured) or the owner's dynload pool. The kernel owner and interrupt
 * context are not restricted.
 */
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
    info = &((LosBoxCB *)runTask->boxCB)->dlInfo;
    if (LD_UpperBoundCheck(info->bgRegionStart, info->bgRegionSize)) {
        return LOS_NOK;
    }
    pool = g_dynloadHeap[GET_MEM_POOL_ID];
    poolStart = (UINTPTR)pool;
    poolEnd = poolStart + ((pool != NULL) ? LOS_MemPoolSizeGet(pool) : 0U);
    if ((CheckLoadRegion(moduleHandle, info->bgRegionStart,
                         info->bgRegionStart + info->bgRegionSize) != LOS_OK) &&
        (CheckLoadRegion(moduleHandle, poolStart, poolEnd) != LOS_OK)) {
        return LOS_NOK;
    }
    return LOS_OK;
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

    ret = ArchDlRegionAlign(moduleHandle->codeSegmentsAddr, (UINT32)moduleHandle->codeSegmentsSize,
                            &alignStart, &alignSize);
    if (ret == LOS_OK) {
        dlInfo->codeStart = alignStart;
        dlInfo->codeSize = alignSize;
    } else {
        goto END;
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

/*
 * End of the static-address relocation (the loader-core call site in
 * LD_DlSegReloc passes the module): align the module's code/data spans,
 * validate them against the owner's valid load area, then publish the
 * module handle and the LOADED status and arm both regions. A span that
 * cannot be aligned keeps its range empty: the region stays disabled and
 * the load proceeds unprotected (fail-safe), the lifecycle stays
 * consistent so the owner can unload and load again.
 */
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
#endif /* LOSCFG_DYNLOAD_DYN_FROM_MEM_STATIC || LOSCFG_DYNLOAD_DYN_FROM_FS_STATIC */

/*
 * Reset the owner's dynload bookkeeping and switch the two protection
 * regions off. A NULL handle or a handle that is not the owner's registered
 * SO is ignored. Called from LOS_ModuleUnload (before the frees) and
 * LOS_LdDestroy (before the pool teardown loop frees the modules).
 */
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
    ownerDl->status = DL_STATUS_NOT_LOADED;
    /* empty ranges: the arch fail-safe disables both regions */
    (VOID)LD_MemprotConfigByDlInfo(ownerDl);
    LOS_IntRestore(intSave);
}

/* last owner the two protection regions were programmed for; (UINT32)-1
 * forces the first switch to program */
STATIC UINT32 g_dlMemProtLastOwner = (UINT32)-1;

/*
 * Retarget the two dynload protection regions to the incoming owner (task
 * switch hook / first-dispatch site; g_curBoxId is already updated). Same
 * box or same kernel -> the regions already hold this owner's permissions,
 * return directly. Otherwise program per the incoming owner's SAVED dlInfo:
 * LOADED -> code RX / data RW, otherwise (LOADING) -> code RW / data RW,
 * NOT_LOADED -> both regions disabled.
 */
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

#endif /* LOSCFG_BOX && LOSCFG_KERNEL_DYNLOAD */
