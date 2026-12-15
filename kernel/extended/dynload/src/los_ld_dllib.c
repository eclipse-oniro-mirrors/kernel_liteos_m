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

#include "los_ld_dllib_pri.h"
#include "los_ld_modulelib_pri.h"
#include "los_ld_commlib_pri.h"
#include "los_ld_elflib_pri.h"
#include "los_ld_macro_pri.h"
#include "los_ld_reloc_pri.h"
#include "los_ld_symlib_pri.h"
#include "los_ld_elflib.h"

#include "stdio.h"
#include "limits.h"
#include "unistd.h"
#include "fcntl.h"
#include "sys/stat.h"
#include "sys/types.h"

#include "los_mux.h"
#include "los_task.h"
#include "los_builddef.h"
#include "los_hwi.h"

#if defined(LOSCFG_ARCH_CORTEX_A7) || defined(LOSCFG_ARCH_CORTEX_A53_AARCH32)
#include "elf.h"
#include "arch/mmu.h"
#endif

#ifdef LOSCFG_KERNEL_DYNLOAD_DYN

#if defined(LOSCFG_DYNLOAD_DYN_FROM_FS) || defined(LOSCFG_DYNLOAD_DYN_FROM_FS_STATIC)
DYNLOAD_PARAM_S g_dynloadParam = { NOZIP };
LITE_OS_SEC_TEXT_MINOR VOID LOS_DynParamReg(const DYNLOAD_PARAM_S *dynloadParam)
{
    if (dynloadParam == NULL) {
        PRINT_ERR("the set param can not be NULL!\n");
        return;
    }

    if ((dynloadParam->enLoadStrategy != ZIP) && (dynloadParam->enLoadStrategy != NOZIP)) {
        PRINT_ERR("Invalid load strategy!\n");
        return;
    }

    if (LD_LoadLock() != LOS_OK) {
        return;
    }

    g_dynloadParam.enLoadStrategy = dynloadParam->enLoadStrategy;
    LD_LoadUnlock();
}
#endif

#if defined(LOSCFG_DYNLOAD_DYN_FROM_FS) || defined(LOSCFG_DYNLOAD_DYN_FROM_MEM) || \
    defined(LOSCFG_DYNLOAD_MEM_PROT_ENABLE)
LITE_OS_SEC_TEXT_MINOR STATIC VOID LD_DlRefCntInc(DynModuleInfo *moduleHandle)
{
    UINT32 idx;

    if (IS_LOADDING(moduleHandle) || !IS_LOADED(moduleHandle)) {
        return;
    }

    ++moduleHandle->refCnt;
    SET_LOADDING(moduleHandle);

    for (idx = 0; idx < N_MAX_MODULES; ++idx) {
        if (moduleHandle->apDlNeeded[idx] == NULL) {
            break;
        }
        LD_DlRefCntInc(moduleHandle->apDlNeeded[idx]);
    }
}

LITE_OS_SEC_TEXT_MINOR DynModuleInfo *LD_DlHandleAlloc(const CHAR *elfFileName)
{
    DynModuleInfo *moduleHandle = LD_ModuleHandleAlloc(elfFileName);
    if (moduleHandle == NULL) {
        return NULL;
    }

    moduleHandle->type = ET_SO;
    SET_LOADDING(moduleHandle);

    return moduleHandle;
}

LITE_OS_SEC_TEXT_MINOR INT32 LD_DlAdd2NeededDlList(DynModuleInfo *downstreamModuleHandle,
                                                   DynModuleInfo * const moduleHandle)
{
    UINT32 idx;

    for (idx = 0; idx < N_MAX_MODULES; ++idx) {
        if (downstreamModuleHandle->apDlNeeded[idx] == NULL) {
            downstreamModuleHandle->apDlNeeded[idx] = moduleHandle;
            return LOS_OK;
        }
    }
    return LOS_NOK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlNeededExtract(const DlInfo *dlInfo)
{
#ifdef LOSCFG_BOX
    /* Isolation design: one SO per owner - dependent SOs are not cascaded. */
    LD_ELF_DYN *dyn = NULL;
    for (dyn = dlInfo->dynamic; dyn->dynTag != LD_DT_NULL; ++dyn) {
        if (dyn->dynTag == LD_DT_NEEDED) {
            PRINT_ERR("DT_NEEDED \"%s\" is not supported with box isolation\n",
                      dlInfo->strTab + dyn->dyn.ptr);
            return LOS_NOK;
        }
    }
    return LOS_OK;
#else
    CHAR *realPath = NULL;
    CHAR *dlNeededName = NULL;
    LD_ELF_DYN *dyn = NULL;
    DynModuleInfo *moduleHandle = NULL;

    for (dyn = dlInfo->dynamic; dyn->dynTag != LD_DT_NULL; ++dyn) {
        if (dyn->dynTag != LD_DT_NEEDED) {
            continue;
        }

        dlNeededName = dlInfo->strTab + dyn->dyn.ptr;
        realPath = LD_FilePathGet(dlNeededName);
        if (realPath == NULL) {
            PRINT_ERR("[%s] no such file: %s\n", __FUNCTION__, dlNeededName);
            return LOS_NOK;
        }

        /* Test if the module is already loaded */
        if (LD_IsModuleTaken(realPath, &moduleHandle) == TRUE) {
            (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], realPath);

            if (LD_DlAdd2NeededDlList(dlInfo->moduleHandle, moduleHandle) != LOS_OK) {
                return LOS_NOK;
            }
            LD_DlRefCntInc(moduleHandle);
            continue;
        }

        moduleHandle = LD_DlHandleAlloc(realPath);
        if (moduleHandle == NULL) {
            (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], realPath);
            return LOS_NOK;
        }
        (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], realPath);

        if (LD_DlAdd2NeededDlList(dlInfo->moduleHandle, moduleHandle) != LOS_OK) {
            return LOS_NOK;
        }

        if (LD_DlLoadEnqueue(moduleHandle) != LOS_OK) {
            return LOS_NOK;
        }
    }

    return LOS_OK;
#endif
}

#ifdef LOSCFG_BOX
LITE_OS_SEC_TEXT_MINOR STATIC UINT32 LD_LoadSegmentsAlignGet(const LD_ELF_PHDR *phdrTbl, UINT16 phNum, UINTPTR *align)
{
    /* Load Segments Align should be the same */
    UINTPTR alignRecord = 0;
    const LD_ELF_PHDR *phdr = NULL;

    for (UINT32 idx = 0; idx < phNum; ++idx) {
        phdr = &phdrTbl[idx];
        if (phdr->type != LD_PT_LOAD) {
            continue;
        }
        UINTPTR alignTmp = phdr->align;
        if (alignRecord == 0) {
            alignRecord = alignTmp;
        }
        if (alignRecord != alignTmp) {
            return LOS_NOK;
        }
    }
    *align = alignRecord;
    return LOS_OK;
}
#endif

LITE_OS_SEC_TEXT_MINOR UINT32 LD_DlPhdrTableLoadSizeGet(const LD_ELF_PHDR *phdrTbl, DlInfo *dlInfo,
                                                        PhdrLoadSizeInfo *maxAddrInfo)
{
    UINT32 idx;
    UINTPTR minVaddr = UINTMAX;
    UINTPTR maxVaddr = 0;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    UINTPTR minCodeVaddr = UINTMAX;
    UINTPTR maxCodeVaddr = 0;
    UINTPTR minDataVaddr = UINTMAX;
    UINTPTR maxDataVaddr = 0;
#endif
    if (maxAddrInfo == NULL) {
        return LOS_NOK;
    }
    BOOL foundPtLoad = FALSE;
    const LD_ELF_PHDR *phdr = NULL;

    for (idx = 0; idx < dlInfo->phNum; ++idx) {
        phdr = &phdrTbl[idx];

        if (phdr->type != LD_PT_LOAD) {
            continue;
        }
        foundPtLoad = TRUE;
        if (phdr->memSize > UINTPTR_MAX - phdr->vAddr) {
            return LOS_NOK;
        }
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
        if (phdr->flags == (LD_PF_R | LD_PF_W)) {
            if (phdr->vAddr < minDataVaddr) {
                minDataVaddr = phdr->vAddr;
            }
            if ((phdr->vAddr + phdr->memSize) > maxDataVaddr) {
                maxDataVaddr = phdr->vAddr + phdr->memSize;
            }
        } else {
            if (phdr->vAddr < minCodeVaddr) {
                minCodeVaddr = phdr->vAddr;
            }
            if ((phdr->vAddr + phdr->memSize) > maxCodeVaddr) {
                maxCodeVaddr = phdr->vAddr + phdr->memSize;
            }
        }
#endif
        if (phdr->vAddr < minVaddr) {
            minVaddr = phdr->vAddr;
        }

        if ((phdr->vAddr + phdr->memSize) > maxVaddr) {
            maxVaddr = phdr->vAddr + phdr->memSize;
        }
    }

    if (!foundPtLoad) {
        minVaddr = 0;
        return LOS_NOK;
    }

    dlInfo->minVaddr = minVaddr;
    maxAddrInfo->maxVaddr = maxVaddr;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    dlInfo->minCodeVaddr = minCodeVaddr;
    dlInfo->minDataVaddr = minDataVaddr;
    maxAddrInfo->maxCodeVaddr = maxCodeVaddr;
    maxAddrInfo->maxDataVaddr = maxDataVaddr;
#endif
    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_SoHdrVerify(const LD_ELF_EHDR *ehdr)
{
    if (LD_ElfHdrVerify(ehdr) != LOS_OK) {
        return LOS_NOK;
    }

    if (ehdr->elfType != LD_ET_DYN) {
        return LOS_NOK;
    }

    /* Check the offset of section header table */
    if (ehdr->elfPhNum == 0) {
        return LOS_NOK;
    }

    /* Check the size of segment */
    if (ehdr->elfPhSize != sizeof(LD_ELF_PHDR)) {
        return LOS_NOK;
    }

    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR INT32 LD_DlReadElfHeader(INT32 fd, const LD_ELF_EHDR *hdr)
{
    SrcInfo srcInfo = { fd, NULL, 0, 0 };
    DestInfo destInfo = { (CHAR *)hdr, sizeof(LD_ELF_EHDR), sizeof(LD_ELF_EHDR) };
    return LD_DlDoRead(&srcInfo, &destInfo);
}

LITE_OS_SEC_TEXT_MINOR INT32 LD_DlReadProgramHeader(INT32 fd, const LD_ELF_PHDR *phdrTbl,
                                                    UINTPTR phdrOff, UINT16 phdrNum)
{
    SrcInfo srcInfo = { fd, NULL, 0, phdrOff };
    UINT32 bufSize = (UINT32)phdrNum * sizeof(LD_ELF_PHDR);
    DestInfo destInfo = { (CHAR *)phdrTbl, bufSize, bufSize };
    return LD_DlDoRead(&srcInfo, &destInfo);
}

STATIC INLINE DynLoadMemCfgType LoadTypeGet(const LD_MEM_CFG_S *memCfg)
{
    if (memCfg == NULL) {
        return MEM_CFG_NULL;
    }
    if (memCfg->regionList[0].type == LD_MEM_TYPE_ALL) {
        return MEM_CFG_ALL;
    } else {
        return MEM_CFG_SPLIT;
    }
}

#ifdef LOSCFG_BOX
STATIC UINT32 LD_CheckConfigAddress(DlInfo *dlInfo, UINTPTR align)
{
    if (dlInfo->memCfg == NULL) {
        return LOS_OK;
    }

    if (align < MIN_ALIGN) {    // align must be 4 or more
        return LOS_NOK;
    }

#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
    align = (align > DYNLOAD_ALIGN_SIZE) ? align : DYNLOAD_ALIGN_SIZE;
#endif

    /* Address should be aligned. */
    for (UINT32 idx = 0; idx < dlInfo->memCfg->regionNum; idx++) {
        if ((dlInfo->memCfg->regionList[idx].address & (align - 1)) != 0) {
            return LOS_NOK;
        }
    }
    return LOS_OK;
}
#endif

/* Reserve a virtual address range big enough to hold all loadable segments of a program header table. */
LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlReserveAddressSpace(const LD_ELF_PHDR *phdrTbl, DlInfo *dlInfo,
                                                             const SrcInfo *srcInfo)
{
    VOID *moduleAddr = NULL;
    PhdrLoadSizeInfo loadSizeRet;
    UINTPTR loadStart = 0;
    UINTPTR loadSize = 0;
    UINTPTR loadBias = 0;
    UINTPTR segmentsAddr = 0;
    BOOL memFromUser = FALSE;
#ifndef LOSCFG_DYNLOAD_XIP
    (VOID)srcInfo;
#endif
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    UINTPTR loadCodeSize = 0;
    UINTPTR loadDataSize = 0;
    UINTPTR loadCodeBias = 0;
    UINTPTR loadDataBias = 0;
    UINTPTR codeSegmentsAddr = 0;
    UINTPTR dataSegmentsAddr = 0;
#endif

    UINT32 ret = LD_DlPhdrTableLoadSizeGet(phdrTbl, dlInfo, &loadSizeRet);
    if ((ret != LOS_OK) || (loadSizeRet.maxVaddr == 0)) {
        return LOS_NOK;
    }
#ifdef LOSCFG_BOX
    UINTPTR phdrAlign = 0;
    if (LD_LoadSegmentsAlignGet(phdrTbl, dlInfo->phNum, &phdrAlign) != LOS_OK) {
        return LOS_ERRNO_LD_SEG_ALIGN_MISMATCH;
    }
    if (LD_CheckConfigAddress(dlInfo, phdrAlign) != LOS_OK) {
        return LOS_ERRNO_LD_CFG_ADDR_ALIGN_FAILED;
    }
    loadSize = LOS_Align(loadSizeRet.maxVaddr - dlInfo->minVaddr, phdrAlign);
#else
    loadSize = LOS_Align(loadSizeRet.maxVaddr, DYNLOAD_ALIGN_SIZE);
#endif
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    loadCodeSize = LOS_Align(loadSizeRet.maxCodeVaddr - dlInfo->minCodeVaddr, phdrAlign);
    loadDataSize = LOS_Align(loadSizeRet.maxDataVaddr - dlInfo->minDataVaddr, phdrAlign);
#endif
    if (LoadTypeGet(dlInfo->memCfg) == MEM_CFG_NULL) {
        moduleAddr = LOS_MemAllocAlign(g_dynloadHeap[GET_MEM_POOL_ID], (UINT32)loadSize, DYNLOAD_ALIGN_SIZE);
        if (moduleAddr == NULL) {
            return LOS_NOK;
        }
        loadStart = LD_SeekAddr((UINTPTR)moduleAddr, dlInfo->minVaddr);
        loadBias = loadStart - dlInfo->minVaddr;
        segmentsAddr = (UINTPTR)moduleAddr;
        memFromUser = FALSE;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
        codeSegmentsAddr = segmentsAddr;
        dataSegmentsAddr = segmentsAddr + loadCodeSize;
    } else if (LoadTypeGet(dlInfo->memCfg) == MEM_CFG_ALL) {
        loadStart = LD_SeekAddr((UINTPTR)(dlInfo->memCfg->regionList[0].address), dlInfo->minVaddr);
        loadBias = loadStart - dlInfo->minVaddr;
        segmentsAddr = (UINTPTR)dlInfo->memCfg->regionList[0].address;
        codeSegmentsAddr = segmentsAddr;
        dataSegmentsAddr = segmentsAddr + loadCodeSize;
        loadDataBias = loadBias;
        loadCodeBias = loadBias;
        memFromUser = TRUE;
    } else {
        for (UINT32 idx = 0; idx < dlInfo->memCfg->regionNum; idx++) {
            if (dlInfo->memCfg->regionList[idx].type == LD_MEM_TYPE_TEXT) {
                loadCodeBias = (UINTPTR)dlInfo->memCfg->regionList[idx].address - dlInfo->minCodeVaddr;
                codeSegmentsAddr = (UINTPTR)dlInfo->memCfg->regionList[idx].address;
            } else {
                loadDataBias = (UINTPTR)dlInfo->memCfg->regionList[idx].address - dlInfo->minDataVaddr;
                dataSegmentsAddr = (UINTPTR)dlInfo->memCfg->regionList[idx].address;
            }
        }
#ifdef LOSCFG_DYNLOAD_XIP
        if ((srcInfo == NULL) || (srcInfo->fileBuf == NULL)) {
            return LOS_NOK;
        }
        loadCodeBias = (UINTPTR)srcInfo->fileBuf - dlInfo->minCodeVaddr;
        codeSegmentsAddr = (UINTPTR)srcInfo->fileBuf + dlInfo->minCodeVaddr;
#endif
        memFromUser = TRUE;
#endif
    }
    dlInfo->loadStart = loadStart;
    dlInfo->loadBias = loadBias;
    dlInfo->moduleHandle->segmentsAddr = segmentsAddr;
    dlInfo->moduleHandle->segmentsSize = loadSize;
    dlInfo->moduleHandle->memFromUser = memFromUser;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    dlInfo->moduleHandle->codeSegmentsAddr = codeSegmentsAddr;
    dlInfo->moduleHandle->dataSegmentsAddr = dataSegmentsAddr;
    dlInfo->moduleHandle->codeSegmentsSize = loadCodeSize;
    dlInfo->moduleHandle->dataSegmentsSize = loadDataSize;
    dlInfo->loadCodeBias = loadCodeBias;
    dlInfo->loadDataBias = loadDataBias;
#endif
    return LOS_OK;
}

LITE_OS_SEC_TEXT_INIT STATIC INT32 LD_DlLoadSegments(const LD_ELF_PHDR *phdrTbl, const DlInfo *dlInfo,
                                                     SrcInfo *srcInfo)
{
    UINT32 idx;
    UINTPTR memSize;
    UINTPTR segmentsSize = 0;
    VOID *vaddr = NULL;
    UINT32 bufSize = 0;
    const LD_ELF_PHDR *phdr = NULL;
    errno_t err;
    DestInfo destInfo;

    for (idx = 0; idx < dlInfo->phNum; ++idx) {
        phdr = &phdrTbl[idx];

        if ((phdr->type != LD_PT_LOAD) || (phdr->memSize == 0)) {
            continue;
        }
        if (LoadTypeGet(dlInfo->memCfg) != MEM_CFG_SPLIT) {
            vaddr = (VOID *)(phdr->vAddr + dlInfo->loadBias);
#ifdef LOSCFG_BOX
            bufSize = (UINT32)(dlInfo->moduleHandle->segmentsSize);
#else
            bufSize = (UINT32)(dlInfo->moduleHandle->segmentsSize - phdr->vAddr);
#endif
            segmentsSize = dlInfo->moduleHandle->segmentsSize;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
        } else {
        if (phdr->flags == (LD_PF_R | LD_PF_W)) {
                vaddr = (VOID *)(phdr->vAddr + dlInfo->loadDataBias);
#ifdef LOSCFG_BOX
                bufSize = (UINT32)(dlInfo->moduleHandle->dataSegmentsSize);
#else
                bufSize = (UINT32)(dlInfo->moduleHandle->dataSegmentsSize - phdr->vAddr);
#endif
                segmentsSize = dlInfo->moduleHandle->dataSegmentsSize;
            } else {
                vaddr = (VOID *)(phdr->vAddr + dlInfo->loadCodeBias);
#ifdef LOSCFG_BOX
                bufSize = (UINT32)(dlInfo->moduleHandle->codeSegmentsSize);
#else
                bufSize = (UINT32)(dlInfo->moduleHandle->codeSegmentsSize - phdr->vAddr);
#endif
            }
#endif
        }
        srcInfo->offset = (off_t)phdr->offset;
        memSize = phdr->memSize;
        destInfo.buf = vaddr;
        destInfo.bufSize = bufSize;
        destInfo.needSize = (UINT32)phdr->fileSize;
        if ((srcInfo->fd < 0) &&
            ((UINTPTR)destInfo.buf == (UINTPTR)srcInfo->fileBuf + (UINTPTR)srcInfo->offset)) {
            continue;
        }
        if (LD_DlDoRead(srcInfo, &destInfo) != LOS_OK) {
            return LOS_NOK;
        }
        /* BSS */
        if (phdr->memSize > phdr->fileSize) {
#ifdef LOSCFG_BOX
            err = memset_s((VOID *)((UINTPTR)vaddr + phdr->fileSize), segmentsSize -
                           phdr->fileSize, 0, memSize - phdr->fileSize);
#else
            err = memset_s((VOID *)((UINTPTR)vaddr + phdr->fileSize), segmentsSize -
                           phdr->vAddr - phdr->fileSize, 0, memSize - phdr->fileSize);
#endif
            if (err != EOK) {
                return LOS_NOK;
            }
        }
#if defined(LOSCFG_ARCH_CORTEX_A7) || defined(LOSCFG_ARCH_CORTEX_A53_AARCH32)
        if (LOS_GET_NX_CFG() && CheckDynNxHeap()) {
            DYN_NX_PROTECT(vaddr, memSize, phdr->flags);
        }
#endif
    }

#ifndef LOSCFG_BOX
    if (LoadTypeGet(dlInfo->memCfg) != MEM_CFG_SPLIT) {
        LD_FlushDCache(dlInfo->moduleHandle->segmentsAddr,
            (dlInfo->moduleHandle->segmentsAddr + dlInfo->moduleHandle->segmentsSize));
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    } else {
        LD_FlushDCache(dlInfo->moduleHandle->codeSegmentsAddr,
            (dlInfo->moduleHandle->codeSegmentsAddr + dlInfo->moduleHandle->codeSegmentsSize));
        LD_FlushDCache(dlInfo->moduleHandle->dataSegmentsAddr,
            (dlInfo->moduleHandle->dataSegmentsAddr + dlInfo->moduleHandle->dataSegmentsSize));
#endif
    }
#endif
    return LOS_OK;
}

/*
 * Ensures that our program header is actually within a loadable
 * segment. This should help catch badly-formed ELF files that
 * would cause the linker to crash later when trying to access it.
 */
LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlCheckPhdr(UINTPTR loaded, const LD_ELF_PHDR *phdrTbl, DlInfo *dlInfo)
{
    UINTPTR segStart = 0;
    UINTPTR segEnd;
    UINTPTR biasAddr = 0;
    UINTPTR loadedEnd = loaded + dlInfo->phNum * sizeof(LD_ELF_PHDR);
    const LD_ELF_PHDR *phdrLimit = phdrTbl + dlInfo->phNum;
    const LD_ELF_PHDR *curPhdr = NULL;

    /* If there is a PT_PHDR, use it directly. */
    for (curPhdr = phdrTbl; curPhdr < phdrLimit; ++curPhdr) {
        if (curPhdr->type != LD_PT_LOAD) {
            continue;
        }
        if (LoadTypeGet(dlInfo->memCfg) != MEM_CFG_SPLIT) {
            segStart = curPhdr->vAddr + dlInfo->loadBias;
            biasAddr = dlInfo->loadBias;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
        } else {
        if (curPhdr->flags == (LD_PF_R | LD_PF_W)) {
                segStart = curPhdr->vAddr + dlInfo->loadDataBias;
                biasAddr = dlInfo->loadDataBias;
            } else {
                segStart = curPhdr->vAddr + dlInfo->loadCodeBias;
                biasAddr = dlInfo->loadCodeBias;
            }
#endif
        }
        segEnd = curPhdr->fileSize + segStart;
        if ((segStart <= loaded) && (loadedEnd <= segEnd)) {
            dlInfo->phdrTbl = (LD_ELF_PHDR *)loaded;
            dlInfo->loadBias = biasAddr;
            return LOS_OK;
        }
    }

    return LOS_NOK;
}

/*
 * Returns the address of the program header table as it appears in the loaded
 * segments in memory. This is in contrast with 'phdrTbl' which
 * is temporary and will be released before the library is relocated.
 */
LITE_OS_SEC_TEXT_MINOR INT32 LD_DlFindPhdr(const LD_ELF_PHDR *phdrTbl, DlInfo *dlInfo)
{
    UINTPTR elfAddr = 0;
    UINTPTR offset;
    LD_ELF_EHDR *ehdr = NULL;
    const LD_ELF_PHDR *phdrLimit = phdrTbl + dlInfo->phNum;
    const LD_ELF_PHDR *curPhdr = NULL;

    /* If there is a PT_PHDR, use it directly. */
    for (curPhdr = phdrTbl; curPhdr < phdrLimit; ++curPhdr) {
        if (curPhdr->type == LD_PT_PHDR) {
            if (LoadTypeGet(dlInfo->memCfg) != MEM_CFG_SPLIT) {
                return LD_DlCheckPhdr(dlInfo->loadBias + curPhdr->vAddr, phdrTbl, dlInfo);
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
            } else {
        if (curPhdr->flags == (LD_PF_R | LD_PF_W)) {
                    return LD_DlCheckPhdr(dlInfo->loadDataBias + curPhdr->vAddr, phdrTbl, dlInfo);
                } else {
                    return LD_DlCheckPhdr(dlInfo->loadCodeBias + curPhdr->vAddr, phdrTbl, dlInfo);
                }
#endif
            }
        }
    }

    /*
     * Otherwise, check the first loadable segment. If its file offset
     * is 0, it starts with the ELF header, and we can trivially find the
     * loaded program header from it.
     */
    for (curPhdr = phdrTbl; curPhdr < phdrLimit; ++curPhdr) {
        if (curPhdr->type == LD_PT_LOAD) {
            if (curPhdr->offset == 0) {
                if (LoadTypeGet(dlInfo->memCfg) != MEM_CFG_SPLIT) {
                    elfAddr = dlInfo->loadBias + curPhdr->vAddr;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
                } else {
                    if (curPhdr->flags == (LD_PF_R | LD_PF_W)) {
                        elfAddr = dlInfo->loadDataBias + curPhdr->vAddr;
                    } else {
                        elfAddr = dlInfo->loadCodeBias + curPhdr->vAddr;
                    }
#endif
                }
                ehdr = (LD_ELF_EHDR *)elfAddr;
                offset = ehdr->elfPhoff;
                return LD_DlCheckPhdr((UINTPTR)ehdr + offset, phdrTbl, dlInfo);
            }
            break;
        }
    }

    return LOS_NOK;
}

LITE_OS_SEC_TEXT_MINOR INT32 LD_DlSoFileOpen(const CHAR *elfFileName)
{
    return open(elfFileName, O_RDONLY);
}

LITE_OS_SEC_TEXT_MINOR VOID LD_DlSoFileClose(INT32 fd)
{
    (VOID)close(fd);
}

LITE_OS_SEC_TEXT_MINOR VOID LD_DlPhdrTableGetDynamicSection(DlInfo *dlInfo, UINT32 *dynamicFlags)
{
    LD_ELF_PHDR *phdrLimit = dlInfo->phdrTbl + dlInfo->phNum;
    LD_ELF_PHDR *curPhdr = NULL;

    /* If there is a PT_PHDR, use it directly. */
    for (curPhdr = dlInfo->phdrTbl; curPhdr < phdrLimit; ++curPhdr) {
        if (curPhdr->type == LD_PT_DYNAMIC) {
            if (LoadTypeGet(dlInfo->memCfg) == MEM_CFG_NULL) {
                dlInfo->dynamic = (LD_ELF_DYN *)(dlInfo->loadBias + curPhdr->vAddr);
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
            } else if (LoadTypeGet(dlInfo->memCfg) == MEM_CFG_ALL) {
                dlInfo->dynamic = (LD_ELF_DYN *)(dlInfo->loadBias + curPhdr->vAddr);
            } else {
                dlInfo->dynamic = (LD_ELF_DYN *)(dlInfo->loadDataBias + curPhdr->vAddr);
#endif
            }
            if (dynamicFlags != NULL) {
                *dynamicFlags = curPhdr->flags;
            }
            return;
        }
    }
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlReadDynamicCheckSymEnt(const LD_ELF_DYN *dyn)
{
    if (dyn->dyn.val != sizeof(LD_ELF_SYM)) {
        PRINT_ERR("invalid DT_SYMENT");
        return LOS_NOK;
    }
    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlReadDynamicSetRelEnt(DlInfo *dlInfo, const LD_ELF_DYN *dyn)
{
    if (dyn->dyn.val != sizeof(LD_ELF_REL)) {
        PRINT_ERR("invalid DT_RELENT");
        return LOS_NOK;
    }
    dlInfo->relocation.relocations.rel.relEntrySize = dyn->dyn.val;
    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlReadDynamicSetRelaEnt(DlInfo *dlInfo, const LD_ELF_DYN *dyn)
{
    if (dyn->dyn.val != sizeof(LD_ELF_RELA)) {
        PRINT_ERR("invalid DT_RELAENT");
        return LOS_NOK;
    }
    dlInfo->relocation.relocations.rela.relEntrySize = dyn->dyn.val;
    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlReadDynamicCheckPltRel(DlInfo *dlInfo, const LD_ELF_DYN *dyn)
{
    if (dyn->dyn.val == LD_DT_REL) {
        dlInfo->relocation.relocations.jmpRel.relEntrySize = sizeof(LD_ELF_REL);
    } else if (dyn->dyn.val == LD_DT_RELA) {
        dlInfo->relocation.relocations.jmpRel.relEntrySize = sizeof(LD_ELF_RELA);
    } else {
        PRINT_ERR("invalid DT_PLTREL, dyn->val : %lu\n", dyn->dyn.val);
        return LOS_NOK;
    }
    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INLINE VOID LD_DlSetHashInfo(DlInfo *dlInfo, const LD_ELF_DYN *dyn)
{
    UINT32 *hash = (UINT32 *)LD_VirtAddrToPhyAddr(dlInfo, dyn->dyn.ptr);
    dlInfo->moduleHandle->hashInfo.bucketSize = hash[0];
    dlInfo->moduleHandle->hashInfo.chainSize  = hash[1];
    /* 2: the number of "bucketSize" and "chainSize" */
    dlInfo->moduleHandle->hashInfo.bucket = hash + 2;
    dlInfo->moduleHandle->hashInfo.chain  = hash + 2 + dlInfo->moduleHandle->hashInfo.bucketSize;
}

LITE_OS_SEC_TEXT_MINOR STATIC INLINE VOID LD_DlSetSymNum(DlInfo *dlInfo, const LD_ELF_DYN *dyn)
{
    dlInfo->symNum = ((UINT32 *)LD_VirtAddrToPhyAddr(dlInfo, dyn->dyn.ptr))[1];
}

LITE_OS_SEC_TEXT_MINOR STATIC VOID LD_DlSetSymInfo(DlInfo *dlInfo, const LD_ELF_DYN *dyn, BOOL hash)
{
    if (hash) {
        LD_DlSetHashInfo(dlInfo, dyn);
    } else {
        LD_DlSetSymNum(dlInfo, dyn);
    }
}

LITE_OS_SEC_TEXT_MINOR INT32 LD_DlReadDynamic(DlInfo *dlInfo, BOOL hash)
{
    LD_ELF_DYN *dyn = NULL;
    INT32 ret = LOS_OK;

    for (dyn = dlInfo->dynamic; (dyn->dynTag != LD_DT_NULL) && (ret == LOS_OK); ++dyn) {
        switch (dyn->dynTag) {
            case LD_DT_HASH:
                LD_DlSetSymInfo(dlInfo, dyn, hash);
                break;
            case LD_DT_STRTAB:
                dlInfo->strTab = (CHAR *)LD_VirtAddrToPhyAddr(dlInfo, dyn->dyn.ptr);
                break;
            case LD_DT_STRSZ:
                dlInfo->strTabSize = dyn->dyn.val;
                break;
            case LD_DT_SYMTAB:
                dlInfo->symTab = (LD_ELF_SYM *)LD_VirtAddrToPhyAddr(dlInfo, dyn->dyn.ptr);
                break;
            case LD_DT_SYMENT:
                ret = LD_DlReadDynamicCheckSymEnt(dyn);
                break;
            case LD_DT_REL:
                dlInfo->relocation.relocations.rel.relTable = LD_VirtAddrToPhyAddr(dlInfo, dyn->dyn.ptr);
                break;
            case LD_DT_RELSZ:
                dlInfo->relocation.relocations.rel.relTableSize = dyn->dyn.val;
                break;
            case LD_DT_RELENT:
                ret = LD_DlReadDynamicSetRelEnt(dlInfo, dyn);
                break;
            case LD_DT_RELA:
                dlInfo->relocation.relocations.rela.relTable = LD_VirtAddrToPhyAddr(dlInfo, dyn->dyn.ptr);
                break;
            case LD_DT_RELASZ:
                dlInfo->relocation.relocations.rela.relTableSize = dyn->dyn.val;
                break;
            case LD_DT_RELAENT:
                ret = LD_DlReadDynamicSetRelaEnt(dlInfo, dyn);
                break;
            case LD_DT_JMPREL:
                dlInfo->relocation.relocations.jmpRel.relTable = LD_VirtAddrToPhyAddr(dlInfo, dyn->dyn.ptr);
                break;
            case LD_DT_PLTRELSZ:
                dlInfo->relocation.relocations.jmpRel.relTableSize = dyn->dyn.val;
                break;
            case LD_DT_PLTREL:
                ret = LD_DlReadDynamicCheckPltRel(dlInfo, dyn);
                break;
            default:
                break;
        }
    }

#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
    /* SPLIT images link .got at the head of the RW segment (see
     * gen_static_ld.py), so that segment's resident address IS the r9 GOT
     * base. These images carry no DT_PLTGOT: -mlong-calls removes every PLT
     * entry, hence the linker emits no .got.plt */
    if (LD_DlGotBaseGet() == 0) {
        const LD_ELF_PHDR *phdr = NULL;
        UINT32 idx;
        for (idx = 0; idx < dlInfo->phNum; ++idx) {
            phdr = &dlInfo->phdrTbl[idx];
            if ((phdr->type == LD_PT_LOAD) && (phdr->flags == (LD_PF_R | LD_PF_W))) {
                LD_DlGotBaseSet(LD_VirtAddrToPhyAddr(dlInfo, phdr->vAddr));
                break;
            }
        }
    }
#endif

    return ret;
}

LITE_OS_SEC_TEXT_MINOR INT32 LD_DlSymTableBuild(const DlInfo *dlInfo)
{
    UINT32 symIndex; /* symbol index */
    CHAR *name = NULL; /* symbol name (plus EOS) */
    LD_ELF_SYM *symbol = NULL; /* current symbol being processed */
    VOID *addr = NULL; /* table resident symbol address */
    INT8 symType = LD_STB_GLOBAL; /* internal value for symbol type */

    if (!LD_ModuleSymTblCreate(dlInfo->moduleHandle,
                               dlInfo->symTab,
                               dlInfo->strTab,
                               dlInfo->symNum)) {
        return LOS_NOK;
    }

    /* Loop thru all symbol table entries in object file. */
    for (symIndex = 0; symIndex < dlInfo->symNum; symIndex++) {
        symbol = dlInfo->symTab + symIndex;
        name = dlInfo->strTab + symbol->stName;

        /* Symbol is neither an undefined external, nor a common symbol */
        if ((symbol->stShndx == LD_SHN_UNDEF) || (symbol->stShndx == LD_SHN_COMMON)) {
            continue;
        }
        if (LoadTypeGet(dlInfo->memCfg) == MEM_CFG_NULL) {
            addr = (VOID *)(symbol->stValue + dlInfo->loadBias);
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
        } else if (LoadTypeGet(dlInfo->memCfg) == MEM_CFG_ALL) {
            addr = (VOID *)(symbol->stValue + dlInfo->loadBias);
        } else {
            if ((symbol->stInfo & LD_STT_OBJECT) != 0) {
                addr = (VOID *)(symbol->stValue + dlInfo->loadDataBias);
            } else {
                addr = (VOID *)(symbol->stValue + dlInfo->loadCodeBias);
            }
#endif
        }

        /* Determine if symbol should be put into symbol table. */
        if (LD_ElfSymIsVisible(symbol)) {
            symType = (INT8)((UINT8)symType | LD_SYM_GLOBAL);
            /* Add symbol to target's symbol table. */
            if (LD_SymAdd(dlInfo->moduleHandle, name, (INT8 *)addr, symType) != LOS_OK) {
                PRINT_ERR("Can't add '%s' to symbol table\n", name);
                return LOS_NOK;
            }
        }
    }

    if (LD_ModuleSymTblSort(dlInfo->moduleHandle) != LOS_OK) {
        PRINT_ERR("sort symbol tbl error!\n");
        return LOS_NOK;
    }

    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlPreLinkImage(DlInfo *dlInfo, BOOL useHash)
{
    LD_DlPhdrTableGetDynamicSection(dlInfo, NULL);

    if (LD_DlReadDynamic(dlInfo, useHash) != LOS_OK) {
        return LOS_NOK;
    }

    if (useHash == TRUE) {
        dlInfo->moduleHandle->strTab = dlInfo->strTab;
        dlInfo->moduleHandle->symTab = dlInfo->symTab;
        return LOS_OK;
    }

    if (LD_DlNeededExtract(dlInfo) != LOS_OK) {
        return LOS_NOK;
    }

    /* Build / update the target's symbol table with symbols found in module's symbol tables. */
    if (LD_DlSymTableBuild(dlInfo) != LOS_OK) {
        return LOS_NOK;
    }

    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlLoadImp(const LD_ELF_PHDR *phdrTbl, DlInfo *dlInfo,
                                                 SrcInfo *srcInfo, BOOL useHash)
{
    /* Reserve space for loadable segment */
    if (LD_DlReserveAddressSpace(phdrTbl, dlInfo, srcInfo) != LOS_OK) {
        return LOS_NOK;
    }

    /* Load loadable to memory */
    if (LD_DlLoadSegments(phdrTbl, dlInfo, srcInfo) != LOS_OK) {
        return LOS_NOK;
    }

    if (LD_DlFindPhdr(phdrTbl, dlInfo) != LOS_OK) {
        return LOS_NOK;
    }

    if (LD_DlPreLinkImage(dlInfo, useHash) != LOS_OK) {
        return LOS_NOK;
    }

    return LOS_OK;
}

#ifdef LOSCFG_DYNLOAD_CPP_LIBRARY
LITE_OS_SEC_TEXT_MINOR STATIC VOID LD_CppSearchSection(const LD_ELF_EHDR *ehdr, const LD_ELF_SHDR *scnHdrTbl,
                                                       const DlInfo *dlInfo, const CHAR *strtbl)
{
    const LD_ELF_SHDR *section = NULL;
    const CHAR *sectionName = NULL;
    DynModuleInfo *moduleHandle = dlInfo->moduleHandle;

    for (UINT32 idx = 0; idx < ehdr->elfShNum; idx++) {
        section = &scnHdrTbl[idx];
        sectionName = strtbl + section->shName;
        if (strcmp(sectionName, ".init_array") == 0) {
            moduleHandle->constructorSize = (UINTPTR)section->shSize;
            moduleHandle->constructorAddr = (CHAR *)dlInfo->loadBias + (UINTPTR)section->shAddr;
        } else if (strcmp(sectionName, ".fini_array") == 0) {
            moduleHandle->destructorAddr = (CHAR *)dlInfo->loadBias + (UINTPTR)section->shAddr;
            moduleHandle->destructorSize = (UINTPTR)section->shSize;
        }
    }
}

#if defined(LOSCFG_DYNLOAD_DYN_FROM_MEM) || defined(LOSCFG_DYNLOAD_DYN_FROM_MEM_STATIC)
LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_MemLoadCppSection(const DlInfo *dlInfo, const SrcInfo *srcInfo)
{
    const LD_ELF_EHDR *ehdr = (LD_ELF_EHDR *)srcInfo->fileBuf;
    const LD_ELF_SHDR *scnHdrTbl = (LD_ELF_SHDR *)LD_SeekAddr(srcInfo->fileBuf, ehdr->elfShoff);
    const LD_ELF_SHDR *shstrtab = &scnHdrTbl[ehdr->elfShStrIndex];
    CHAR *strtbl = NULL;

    strtbl = (CHAR *)(shstrtab->shOffset + srcInfo->fileBuf);
    LD_CppSearchSection(ehdr, scnHdrTbl, dlInfo, strtbl);
    return LOS_OK;
}
#endif

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlReadElf(INT32 fd, UINT32 seekSize, CHAR *buf, UINT32 readSize)
{
    SrcInfo srcInfo = { fd, NULL, 0, seekSize };
    DestInfo destInfo = { buf, readSize, readSize };
    return LD_DlDoRead(&srcInfo, &destInfo);
}

LITE_OS_SEC_TEXT_MINOR STATIC LD_ELF_SHDR *LD_DlReadSectionsTbl(INT32 fd, const LD_ELF_EHDR *ehdr, UINT32 scnHdrTblSize)
{
    LD_ELF_SHDR *scnHdrTbl = NULL;

    scnHdrTbl = (LD_ELF_SHDR *)LOS_MemAlloc(g_dynloadHeap[GET_MEM_POOL_ID], scnHdrTblSize);
    if (scnHdrTbl == NULL) {
        return NULL;
    }
    /* Read section tables. */
    if (LD_DlReadElf(fd, ehdr->elfShoff, (CHAR *)scnHdrTbl, scnHdrTblSize) != LOS_OK) {
        (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], scnHdrTbl);
        return NULL;
    }
    return scnHdrTbl;
}

LITE_OS_SEC_TEXT_MINOR STATIC CHAR *LD_DlReadShStrTbl(INT32 fd, const LD_ELF_SHDR *shstrtab)
{
    CHAR *strtbl = NULL;

    strtbl = (CHAR *)LOS_MemAlloc(g_dynloadHeap[GET_MEM_POOL_ID], shstrtab->shSize);
    if (strtbl == NULL) {
        return NULL;
    }
    /* Read string tables. */
    if (LD_DlReadElf(fd, shstrtab->shOffset, (CHAR *)strtbl, shstrtab->shSize) != LOS_OK) {
        (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], strtbl);
        return NULL;
    }
    return strtbl;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_FsLoadCppSection(const LD_ELF_EHDR *ehdr, const DlInfo *dlInfo, INT32 fd)
{
    LD_ELF_SHDR *scnHdrTbl = NULL;
    UINT32 scnHdrTblSize = ehdr->elfShNum * (UINT32)(sizeof(LD_ELF_SHDR));
    LD_ELF_SHDR *shstrtab = NULL;
    CHAR *strtbl = NULL;

    scnHdrTbl = LD_DlReadSectionsTbl(fd, ehdr, scnHdrTblSize);
    if (scnHdrTbl == NULL) {
        return LOS_NOK;
    }

    shstrtab = &scnHdrTbl[ehdr->elfShStrIndex];
    strtbl = LD_DlReadShStrTbl(fd, shstrtab);
    if (strtbl == NULL) {
        (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], scnHdrTbl);
        return LOS_NOK;
    }

    LD_CppSearchSection(ehdr, scnHdrTbl, dlInfo, strtbl);
    (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], strtbl);
    (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], scnHdrTbl);
    return LOS_OK;
}
#endif

LITE_OS_SEC_TEXT_MINOR INT32 LD_DlLoad(const SrcInfo *srcInfo, DlInfo *dlInfo, const VOID *args)
{
    INT32 fd;
    LD_ELF_EHDR ehdr = {{0}};
    DynModuleInfo *moduleHandle = dlInfo->moduleHandle;
    LD_ELF_PHDR *phdrTbl = NULL;
    SrcInfo newSrcInfo = { -1, NULL, 0, 0 };
    dlInfo->memCfg = (LD_MEM_CFG_S *)args;

    (VOID)srcInfo;
    ++moduleHandle->refCnt;

    fd = LD_DlSoFileOpen(moduleHandle->moduleFileName);
    if (fd < 0) {
        goto LOS_ERREND;
    }

    /* Read & check the elf header */
    if (LD_DlReadElfHeader(fd, &ehdr) != LOS_OK) {
        goto LOS_ERREND_FILEREAD;
    }

    if (LD_SoHdrVerify(&ehdr) != LOS_OK) {
        PRINT_ERR("So Elf head Error!\n");
        goto LOS_ERREND_FILEREAD;
    }

    dlInfo->phNum = ehdr.elfPhNum;

    phdrTbl = LOS_MemAlloc(g_dynloadHeap[GET_MEM_POOL_ID], ehdr.elfPhNum * sizeof(LD_ELF_PHDR));
    if (phdrTbl == NULL) {
        goto LOS_ERREND_FILEREAD;
    }
    /* Read program header */
    if (LD_DlReadProgramHeader(fd, phdrTbl, ehdr.elfPhoff, ehdr.elfPhNum) != LOS_OK) {
        goto LOS_ERREND_FILEREAD;
    }
    newSrcInfo.fd = fd;
    if (LD_DlLoadImp(phdrTbl, dlInfo, &newSrcInfo, FALSE) != LOS_OK) {
        goto LOS_ERREND_FILEREAD;
    }
#ifdef LOSCFG_DYNLOAD_CPP_LIBRARY
    if (LD_FsLoadCppSection(&ehdr, dlInfo, fd) != LOS_OK) {
        goto LOS_ERREND_FILEREAD;
    }
#endif
    LD_DlSoFileClose(fd);
    (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], phdrTbl);

    return LOS_OK;

LOS_ERREND_FILEREAD:
    LD_DlSoFileClose(fd);
LOS_ERREND:
    if (phdrTbl != NULL) {
        (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], phdrTbl);
    }
    (VOID)LD_ModuleUnload(moduleHandle);
    return LOS_NOK;
}

LITE_OS_SEC_TEXT_MINOR LD_ELF_EHDR *LD_ZipDlReadElfHeader(UINTPTR moduleAddr)
{
    return (LD_ELF_EHDR *)LD_SeekAddr(moduleAddr, 0);
}

LITE_OS_SEC_TEXT_MINOR LD_ELF_PHDR *LD_ZipDlReadProgramHeader(UINTPTR moduleAddr, UINTPTR phoff)
{
    return (LD_ELF_PHDR *)LD_SeekAddr(moduleAddr, phoff);
}

LITE_OS_SEC_TEXT_MINOR STATIC UINTPTR LD_ZipDlReadFile2Mem(const CHAR *elfFileName, UINTPTR buffAddr)
{
    SrcInfo srcInfo = { -1, NULL, 0, 0 };
    DestInfo destInfo = { (CHAR *)buffAddr, 0, 0 };
    struct stat statBuff = {0};

    if (stat(elfFileName, &statBuff) < 0) {
        return LOS_NOK;
    }
    if (statBuff.st_size > (INT_MAX - 1)) {
        return LOS_NOK;
    }
    destInfo.bufSize = (UINT32)statBuff.st_size;
    destInfo.needSize = (UINT32)statBuff.st_size;

    srcInfo.fd = open(elfFileName, O_RDONLY);
    if (srcInfo.fd < 0) {
        return LOS_NOK;
    }
    srcInfo.offset = 0;

    if (LD_DlDoRead(&srcInfo, &destInfo) != LOS_OK) {
        goto LOS_ERREND;
    }

    if (close(srcInfo.fd) < 0) {
        return LOS_NOK;
    }

    return LOS_OK;

LOS_ERREND:
    (VOID)close(srcInfo.fd);
    return LOS_NOK;
}

LITE_OS_SEC_TEXT_MINOR STATIC UINT32 LD_ZipDlLoadSizeGet(const CHAR *elfFileName, DlInfo *dlInfo,
                                                         PhdrLoadSizeInfo *loadSizeInfo)
{
    UINTPTR moduleAddr = 0;
    UINTPTR loadSize = 0;
    LD_ELF_EHDR *hdr = NULL;
    UINT32 fileSize = 0;
    struct stat statBuff = {0};
    if (loadSizeInfo == NULL) {
        return LOS_NOK;
    }
    if (stat(elfFileName, &statBuff) < 0) {
        goto OUT;
    }
    if (statBuff.st_size > (INT_MAX - 1)) {
        goto OUT;
    }
    fileSize = (UINT32)statBuff.st_size;

    moduleAddr = (UINTPTR)LOS_MemAlloc(g_dynloadHeap[GET_MEM_POOL_ID], fileSize);
    if (moduleAddr == 0) {
        goto OUT;
    }

    if (LD_ZipDlReadFile2Mem(elfFileName, moduleAddr) != LOS_OK) {
        goto OUT;
    }

    /* Get ELF file's Header. */
    hdr = LD_ZipDlReadElfHeader(moduleAddr);
    if (LD_SoHdrVerify(hdr) != LOS_OK) {
        PRINT_ERR("So Elf head Error!\n");
        goto OUT;
    }

    /* Get program header. */
    dlInfo->phdrTbl = LD_ZipDlReadProgramHeader(moduleAddr, hdr->elfPhoff);

    /* Calculate the load size. */
    dlInfo->phNum = hdr->elfPhNum;
    LD_DlPhdrTableLoadSizeGet(dlInfo->phdrTbl, dlInfo, loadSizeInfo);
    loadSize = loadSizeInfo->maxVaddr;

OUT:
    if (moduleAddr != 0) {
        (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], (VOID *)moduleAddr);
    }

    /* if load size is not zero or less than filesize, read the zip file to memory directly. */
    loadSizeInfo->maxVaddr = ((loadSize < fileSize) && (loadSize != 0)) ? fileSize : loadSize;
    /* return 0 means error or there's no loadable segments. */
    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR UINT32 LD_ZipDlLoadFile(const CHAR *elfFileName, DlInfo *dlInfo)
{
    UINTPTR moduleAddr = 0;
    PhdrLoadSizeInfo loadSize;

    UINT32 ret = LD_ZipDlLoadSizeGet(elfFileName, dlInfo, &loadSize);
    if ((ret != LOS_OK) || (loadSize.maxVaddr == 0)) {
        goto OUT;
    }

    loadSize.maxVaddr = LOS_Align(loadSize.maxVaddr, DYNLOAD_ALIGN_SIZE);

    moduleAddr = (UINTPTR)LOS_MemAllocAlign(g_dynloadHeap[GET_MEM_POOL_ID], (UINT32)loadSize.maxVaddr, DYNLOAD_ALIGN_SIZE);
    if (moduleAddr == 0) {
        goto OUT;
    }

    if (LD_ZipDlReadFile2Mem(elfFileName, moduleAddr) != LOS_OK) {
        goto OUT;
    }

    dlInfo->moduleHandle->segmentsAddr = moduleAddr;
    dlInfo->moduleHandle->segmentsSize = loadSize.maxVaddr;

    return LOS_OK;

OUT:
    if (moduleAddr != 0) {
        (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], (VOID *)moduleAddr);
    }

    return LOS_NOK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_ZipDlLoadFix(UINTPTR moduleAddr, DlInfo *dlInfo)
{
    INT32 idx;
    VOID *noAlignedAddr = NULL;
    VOID *alignedAddr = NULL;
    LD_ELF_PHDR *phdrTbl = dlInfo->phdrTbl;
    LD_ELF_PHDR *phdr = NULL;
    UINTPTR moveOffset;
    errno_t err;

    for (idx = (INT32)dlInfo->phNum - 1; idx >= 0; --idx) {
        phdr = &phdrTbl[idx];
        if ((phdr->type != LD_PT_LOAD) || (phdr->memSize == 0)) {
            continue;
        }

        noAlignedAddr = (VOID *)LD_SeekAddr(moduleAddr, phdr->offset);
        alignedAddr = (VOID *)LD_SeekAddr(moduleAddr, phdr->vAddr);
        err = memmove_s(alignedAddr, (moduleAddr + dlInfo->moduleHandle->segmentsSize - (UINTPTR)alignedAddr),
                        noAlignedAddr, phdr->fileSize);
        if (err != EOK) {
            PRINT_ERR("%s,%d failed\n", __func__, __LINE__);
            return LOS_NOK;
        }

        /* the pointer to the program header need move together with the segment. */
        if (((UINTPTR)phdrTbl >= (UINTPTR)noAlignedAddr) &&
            ((UINTPTR)phdrTbl <= ((UINTPTR)noAlignedAddr + phdr->fileSize))) {
            moveOffset = (UINTPTR)alignedAddr - (UINTPTR)noAlignedAddr;
            phdr = (LD_ELF_PHDR *)((UINTPTR)phdr + moveOffset);
            phdrTbl = (LD_ELF_PHDR *)((UINTPTR)phdrTbl + moveOffset);
        }

        /* BSS */
        if (phdr->memSize > phdr->fileSize) {
            err = memset_s((VOID *)((UINTPTR)alignedAddr + phdr->fileSize), (moduleAddr +
                           dlInfo->moduleHandle->segmentsSize - ((UINTPTR)alignedAddr + phdr->fileSize)),
                           0, phdr->memSize - phdr->fileSize);
            if (err != EOK) {
                PRINT_ERR("%s,%d failed\n", __func__, __LINE__);
                return LOS_NOK;
            }
        }
    }

    /* point to the program head table, it's may be moved in a loadable segment. */
    dlInfo->phdrTbl = phdrTbl;
    dlInfo->loadStart = LD_SeekAddr(moduleAddr, dlInfo->minVaddr);
    dlInfo->loadBias = dlInfo->loadStart - dlInfo->minVaddr;

    if (LoadTypeGet(dlInfo->memCfg) != MEM_CFG_SPLIT) {
        LD_FlushDCache(dlInfo->moduleHandle->segmentsAddr,
            dlInfo->moduleHandle->segmentsAddr + dlInfo->moduleHandle->segmentsSize);
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    } else {
        LD_FlushDCache(dlInfo->moduleHandle->codeSegmentsAddr,
            (dlInfo->moduleHandle->codeSegmentsAddr + dlInfo->moduleHandle->codeSegmentsSize));
        LD_FlushDCache(dlInfo->moduleHandle->dataSegmentsAddr,
            (dlInfo->moduleHandle->dataSegmentsAddr + dlInfo->moduleHandle->dataSegmentsSize));
#endif
    }
    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR INT32 LD_ZipDlLoad(const SrcInfo *srcInfo, DlInfo *dlInfo, const VOID *args)
{
    (VOID)args;
    LD_ELF_EHDR *ehdr = NULL;
    DynModuleInfo *moduleHandle = dlInfo->moduleHandle;

    (VOID)srcInfo;
    ++moduleHandle->refCnt;

    if (LD_ZipDlLoadFile(moduleHandle->moduleFileName, dlInfo) != LOS_OK) {
        goto LOS_ERREND;
    }

    /* Read & check the elf header */
    ehdr = LD_ZipDlReadElfHeader(moduleHandle->segmentsAddr);
    if (LD_SoHdrVerify(ehdr) != LOS_OK) {
        PRINT_ERR("So Elf head Error!\n");
        goto LOS_ERREND;
    }

    dlInfo->phNum = ehdr->elfPhNum;

    /* Read program header */
    dlInfo->phdrTbl = LD_ZipDlReadProgramHeader(moduleHandle->segmentsAddr, ehdr->elfPhoff);

    if (LD_ZipDlLoadFix(moduleHandle->segmentsAddr, dlInfo) != LOS_OK) {
        goto LOS_ERREND;
    }

    if (LD_DlFindPhdr(dlInfo->phdrTbl, dlInfo) != LOS_OK) {
        goto LOS_ERREND;
    }

    if (LD_DlPreLinkImage(dlInfo, FALSE) != LOS_OK) {
        goto LOS_ERREND;
    }

    return LOS_OK;

LOS_ERREND:
    (VOID)LD_ModuleUnload(moduleHandle);
    return LOS_NOK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlSegRelocSetRelParam(const DlInfo *dlInfo, const LD_ELF_RELA *rela,
                                                             LDRelocParam *relocParam)
{
    if (relocParam->shType == LD_SHT_RELA) {
        relocParam->addend = rela->addend;
    }

    relocParam->position = LD_VirtAddrToPhyAddr(dlInfo, rela->offset);
    if (LD_SymLoadAddrGet(dlInfo, LD_ELF_R_SYM(rela->info), &relocParam->symAdd) != LOS_OK) {
        PRINT_ERR("cannot relocate symbol \"%s\"\n",
                  (dlInfo->strTab + dlInfo->symTab[LD_ELF_R_SYM(rela->info)].stName));
        return LOS_NOK;
    }
    relocParam->relocType = LD_ELF_R_TYPE(rela->info);
    if (LoadTypeGet(dlInfo->memCfg) == MEM_CFG_SPLIT) {
        UINTPTR target = (relocParam->shType == LD_SHT_RELA) ? (UINTPTR)rela->addend :
                         *(UINT32 *)(UINTPTR)relocParam->position;
        relocParam->baseSegment = LD_VirtAddrToPhyAddr(dlInfo, target) - target;
    } else {
        relocParam->baseSegment = dlInfo->loadBias;
    }
    return  LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR STATIC BOOL LD_SetModuleInfo(DynModuleInfo **moduleHandle, const CHAR *elfFileName)
{
    *moduleHandle = LD_DlHandleAlloc(elfFileName);
    if (*moduleHandle == NULL) {
        return FALSE;
    }
    (*moduleHandle)->type = ET_SO;

    INC_SOHEAD(*moduleHandle);
    return TRUE;
}

LITE_OS_SEC_TEXT_MINOR STATIC UINT32 LD_SoRelocCheckError(const RelocationInfo *relocInfo)
{
    if (relocInfo->relTableSize == 0) {
        PRINT_ERR("reloc table size error!\n");
        return LOS_NOK;
    }

    if ((relocInfo->relEntrySize != sizeof(LD_ELF_REL)) &&
        (relocInfo->relEntrySize != sizeof(LD_ELF_RELA))) {
        PRINT_ERR("reloc entry size error!\n");
        return LOS_NOK;
    }

    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_DlSegArchReloc(const DlInfo *dlInfo, const RelocationInfo *relocInfos)
{
    UINT32 ret;
    UINTPTR index;
    LD_ELF_RELA *rela = NULL;
    UINTPTR relCount;
    UINTPTR bytes; /* Sizeof reloc entry. */
    LDRelocParam relocParam = {0};

    bytes = relocInfos->relEntrySize;
    relCount = relocInfos->relTableSize / bytes;
    relocParam.shType = (bytes == sizeof(LD_ELF_REL)) ? LD_SHT_REL : LD_SHT_RELA;

    /* Loop thru the relocation section headers */
    for (index = 0; index < relCount; ++index) {
        rela = (LD_ELF_RELA *)(relocInfos->relTable + (bytes * index));

        /*
        * Calculate actual remote address that needs relocation, and perform
        * external or section relative relocation.
        */
        if (LD_DlSegRelocSetRelParam(dlInfo, rela, &relocParam) == LOS_NOK) {
            return LOS_NOK;
        }

        /* Do relocation */
        ret = ArchSegRelocImp(rela, &relocParam);
        if (ret != LOS_OK) {
            PRINT_ERR("reloc error, type %lu\n", LD_ELF_R_TYPE(rela->info));
            return LOS_NOK;
        }
    }

    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR INT32 LD_DlSegReloc(const DlInfo *dlInfo)
{
    UINT32 relTypeIndex;

    for (relTypeIndex = 0; relTypeIndex < RELOCATIONINFO_COUNT; relTypeIndex++) {
        if (ArchSegRelocTblCheck(&dlInfo->relocation.rellocationInfos[relTypeIndex]) != LOS_OK) {
            continue;
        }

        if (LD_SoRelocCheckError(&dlInfo->relocation.rellocationInfos[relTypeIndex]) != LOS_OK) {
            return LOS_NOK;
        }

        if (LD_DlSegArchReloc(dlInfo, &dlInfo->relocation.rellocationInfos[relTypeIndex]) != LOS_OK) {
            return LOS_NOK;
        }
    }

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    if (ArchDynloadFinish(dlInfo->moduleHandle) != LOS_OK) {
        return LOS_NOK;
    }
#else
    LD_FlushDCache(dlInfo->moduleHandle->segmentsAddr, (dlInfo->moduleHandle->segmentsAddr +
                   dlInfo->moduleHandle->segmentsSize));
    LD_FlushICache();
#endif
    return LOS_OK;
}

STATIC LoadFunc LD_SoLoadFuncGet(DYN_LOAD_MODE mode)
{
#if defined(LOSCFG_DYNLOAD_DYN_FROM_MEM) || defined(LOSCFG_DYNLOAD_DYN_FROM_MEM_STATIC)
    if (mode == LD_MODE_MEM) {
        return LD_DlMemLoad;
    }
#endif

#if defined(LOSCFG_DYNLOAD_DYN_FROM_FS) || defined(LOSCFG_DYNLOAD_DYN_FROM_FS_STATIC)
    if (mode == LD_MODE_FS) {
        if (g_dynloadParam.enLoadStrategy == ZIP) {
            return LD_ZipDlLoad;
        } else if (g_dynloadParam.enLoadStrategy == NOZIP) {
            return LD_DlLoad;
        } else {
            PRINT_ERR("invalid so load strategy!\n");
            return NULL;
        }
    }
#endif

    PRINT_ERR("invalid so load mode, mode = %d\n", mode);
    return NULL;
}

#ifdef LOSCFG_DYNLOAD_CPP_LIBRARY
LITE_OS_SEC_TEXT_MINOR STATIC VOID LD_ExcuteConstructor(DynModuleInfo *moduleHandle)
{
    UINTPTR *start = NULL;
    InitFunc initFunc = NULL;
    UINT32 size = 0;

    if (moduleHandle->constructorSize == 0) {
        return;
    }

    start = (UINTPTR *)moduleHandle->constructorAddr;
    for (; size < moduleHandle->constructorSize; ++start) {
        size += (UINT32)sizeof(UINTPTR);
        initFunc = (InitFunc)(*start);
        initFunc();
    }
    moduleHandle->constructorAddr = NULL;
    moduleHandle->constructorSize = 0;
}
#endif

LITE_OS_SEC_TEXT_MINOR VOID *LD_DynLoadModule(const SrcInfo *srcInfo, const CHAR *realPath,
                                              const LD_MEM_CFG_S *cfg, DYN_LOAD_MODE mode)
{
    DynModuleInfo *moduleHandle = NULL;

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    INT32 ret = LD_BoxDlInfoPrepare(cfg);
    if (ret != LOS_OK) {
        goto LOS_ERREND;
    }
#elif !defined(LOSCFG_BOX)
    (VOID)ArchDynloadPrepare();
#endif

    /* Test if the module is already loaded */
    if (LD_IsModuleTaken(realPath, &moduleHandle) == TRUE) {
        if (!IS_LOADED(moduleHandle)) {
            goto LOS_ERREND;
        }
        LD_DlRefCntInc(moduleHandle);
        INC_SOHEAD(moduleHandle);
        /* need clear the temp flags. */
        goto LOS_END;
    }

    if (LD_SetModuleInfo(&moduleHandle, realPath) == FALSE) {
        goto LOS_ERREND;
    }

    if (LD_DlLoadAll(srcInfo, moduleHandle, LD_SoLoadFuncGet(mode), (VOID *)cfg) != LOS_OK) {
        goto LOS_ERREND;
    }

    if (LD_DlRelocAll(LD_DlSegReloc) != LOS_OK) {
        (VOID)LD_ModuleUnload(moduleHandle);
        goto LOS_ERREND;
    }
#ifdef LOSCFG_DYNLOAD_CPP_LIBRARY
    LD_ExcuteConstructor(moduleHandle);
#endif
    goto LOS_END;

LOS_ERREND:
    moduleHandle = NULL;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    LD_UpdateDlStatus(DL_STATUS_NOT_LOADED);
#endif

LOS_END:
    LD_FlagsClear();
    return moduleHandle;
}
#endif

#ifdef LOSCFG_DYNLOAD_DYN_FROM_FS
LITE_OS_SEC_TEXT_MINOR VOID *LOS_SoLoad(const CHAR *elfFileName)
{
    CHAR *realPath = NULL;
    DynModuleInfo *moduleHandle = NULL;

    if (LD_LoadLock() != LOS_OK) {
        return NULL;
    }

    if (LD_IsLoaderInit() == FALSE) {
        if (LD_Init() != LOS_OK) {
            goto OUT;
        }
    }

    realPath = LD_FilePathGet(elfFileName);
    if (realPath == NULL) {
        PRINT_ERR("[%s] no such file: %s\n", __FUNCTION__, elfFileName);
        goto OUT;
    }
    moduleHandle = LD_DynLoadModule(NULL, realPath, NULL, LD_MODE_FS);

    (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], realPath);

OUT:
    LD_LoadUnlock();
    return moduleHandle;
}
#endif /* LOSCFG_DYNLOAD_DYN_FROM_FS */

#ifdef LOSCFG_DYNLOAD_DYN_FROM_FS_STATIC
LITE_OS_SEC_TEXT_MINOR VOID *LOS_SoLoadStatic(const CHAR *elfFileName, const LD_MEM_CFG_S *cfg)
{
    CHAR *realPath = NULL;
    DynModuleInfo *moduleHandle = NULL;

    if (LD_LoadLock() != LOS_OK) {
        return NULL;
    }

    if (LD_IsLoaderInit() == FALSE) {
        if (LD_Init() != LOS_OK) {
            goto OUT;
        }
    }

    realPath = LD_FilePathGet(elfFileName);
    if (realPath == NULL) {
        PRINT_ERR("[%s] no such file: %s\n", __FUNCTION__, elfFileName);
        goto OUT;
    }

    moduleHandle = LD_DynLoadModule(NULL, realPath, cfg, LD_MODE_FS);

    (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], realPath);

OUT:
    LD_LoadUnlock();
    return moduleHandle;
}
#endif /* LOSCFG_DYNLOAD_DYN_FROM_FS_STATIC */

#if defined(LOSCFG_DYNLOAD_DYN_FROM_MEM) || defined(LOSCFG_DYNLOAD_DYN_FROM_MEM_STATIC)
LITE_OS_SEC_TEXT_MINOR INT32 LD_DlMemLoad(const SrcInfo *srcInfo, DlInfo *dlInfo, const VOID *args)
{
    LD_ELF_EHDR *ehdr = NULL;
    DynModuleInfo *moduleHandle = dlInfo->moduleHandle;
    LD_ELF_PHDR *phdrTbl = NULL;
    UINT32 needSize;
    dlInfo->memCfg = (LD_MEM_CFG_S *)args;

    ++moduleHandle->refCnt;

    /* Read & check the elf header */
    needSize = sizeof(LD_ELF_EHDR);
    if (srcInfo->fileSize < needSize) {
        return LOS_NOK;
    }
    ehdr = (LD_ELF_EHDR *)srcInfo->fileBuf;
    if (LD_SoHdrVerify(ehdr) != LOS_OK) {
        PRINT_ERR("So Elf head Error!\n");
        return LOS_NOK;
    }

    dlInfo->phNum = ehdr->elfPhNum;
    needSize = ehdr->elfPhNum * sizeof(LD_ELF_PHDR);
    /* Read program header */
    if (srcInfo->fileSize < (ehdr->elfPhoff + needSize)) {
        return LOS_NOK;
    }
    phdrTbl = (LD_ELF_PHDR *)(srcInfo->fileBuf + ehdr->elfPhoff);

    /* Reserve space for loadable segment */
    if (LD_DlLoadImp(phdrTbl, dlInfo, (SrcInfo *)srcInfo, FALSE) != LOS_OK) {
        goto LOS_ERREND;
    }
#ifdef LOSCFG_DYNLOAD_CPP_LIBRARY
    if (LD_MemLoadCppSection(dlInfo, srcInfo) != LOS_OK) {
        goto LOS_ERREND;
    }
#endif
    return LOS_OK;

LOS_ERREND:
    (VOID)LD_ModuleUnload(moduleHandle);
    return LOS_NOK;
}
#endif /* LOSCFG_DYNLOAD_DYN_FROM_MEM */

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
STATIC VOID LD_DynSizeInfoUpdate(LD_MEM_CFG_S *cfg, size_t codeSize, size_t dataSize, size_t totalSize)
{
    LD_MEM_REGION_S *region = NULL;
    for (UINT32 i = 0; i < cfg->regionNum; i++) {
        region = &cfg->regionList[i];
        switch (region->type) {
            case LD_MEM_TYPE_ALL:
                region->size = totalSize;
                break;
            case LD_MEM_TYPE_TEXT:
                region->size = codeSize;
                break;
            case LD_MEM_TYPE_DATA:
                region->size = dataSize;
                break;
            default:
                LOS_ASSERT(FALSE);
        }
    }
}

#ifdef LOSCFG_BOX
STATIC size_t LD_DynAlignSizeGet(BOOL isSplitLoad, UINTPTR align, size_t *codeSize, size_t *dataSize)
{
    if (isSplitLoad) {
        *codeSize = LOS_Align(*codeSize, align);
        *dataSize = LOS_Align(*dataSize, align);
        return *codeSize + *dataSize;
    } else {
        return LOS_Align(*codeSize + *dataSize, align);
    }
}
#else
STATIC size_t LD_DynAlignSizeGet(BOOL isSplitLoad, size_t *codeSize, size_t *dataSize)
{
    if (isSplitLoad) {
        *codeSize = LOS_Align(*codeSize, DYNLOAD_ALIGN_SIZE);
        *dataSize = LOS_Align(*dataSize, DYNLOAD_ALIGN_SIZE);
        return *codeSize + *dataSize;
    } else {
        return LOS_Align(*codeSize + *dataSize, DYNLOAD_ALIGN_SIZE);
    }
}
#endif

#ifdef LOSCFG_DYNLOAD_DYN_FROM_MEM_STATIC
LITE_OS_SEC_TEXT_MINOR UINT32 LD_DynHdrVerify(const LD_ELF_EHDR *ehdr)
{
    if (LD_ElfHdrVerify(ehdr) != LOS_OK) {
        return LOS_NOK;
    }
    /* Check module type */
    if ((ehdr->elfType != LD_ET_DYN)) {
        return LOS_NOK;
    }
    if (ehdr->elfPhNum == 0) {
        return LOS_NOK;
    }
    /* Check the size of section */
    if (ehdr->elfPhSize != sizeof(LD_ELF_PHDR)) {
        return LOS_NOK;
    }
    return LOS_OK;
}
#endif
#endif

#ifdef LOSCFG_DYNLOAD_DYN_FROM_MEM_STATIC
LITE_OS_SEC_TEXT_MINOR UINT32 LD_DynSizeGet(const CHAR *elfFileBuf, UINT32 bufLen, LD_MEM_CFG_S *cfg)
{
    LOS_ASSERT(cfg != NULL);
    LOS_ASSERT(cfg->regionNum <= LD_MEM_TYPE_MAX);

    size_t dataSize = 0;
    size_t codeSize = 0;
    size_t totalSize = 0;

    const LD_ELF_PHDR *phdr = NULL;
    const LD_ELF_EHDR *ehdr = (LD_ELF_EHDR *)LD_SeekAddr((UINTPTR)elfFileBuf, 0);

    const LD_ELF_PHDR *phdrTbl = (LD_ELF_PHDR *)LD_SeekAddr((UINTPTR)elfFileBuf, ehdr->elfPhoff);
    if (LD_DynHdrVerify(ehdr) != LOS_OK) {
        return LOS_ERRNO_LD_INVALID_ELF;
    }

#ifdef LOSCFG_BOX
    UINTPTR phdrAlign = 0;
    if (LD_LoadSegmentsAlignGet(phdrTbl, ehdr->elfPhNum, &phdrAlign) != LOS_OK) {
        return LOS_NOK;
    }
#endif

    for (UINT32 phdrIdx = 0; phdrIdx < ehdr->elfPhNum; phdrIdx++) {
        phdr = &phdrTbl[phdrIdx];
        if (phdr->type != LD_PT_LOAD) {
            continue;
        }
        if (phdr->flags == (LD_PF_R | LD_PF_W)) {
            dataSize += phdr->memSize;
            dataSize = LOS_Align(dataSize, phdr->align);
        } else {
            codeSize += phdr->memSize;
            codeSize = LOS_Align(codeSize, phdr->align);
        }
    }
#ifdef LOSCFG_BOX
    totalSize = LD_DynAlignSizeGet(LoadTypeGet(cfg), phdrAlign, &codeSize, &dataSize);
#else
    totalSize = LD_DynAlignSizeGet(LoadTypeGet(cfg), &codeSize, &dataSize);
#endif
    /* save result to user config structure */
    LD_DynSizeInfoUpdate(cfg, codeSize, dataSize, totalSize);
    return LOS_OK;
}
#endif

#ifdef LOSCFG_DYNLOAD_DYN_FROM_FS_STATIC
LITE_OS_SEC_TEXT_MINOR UINT32 LOS_DynSizeGetFromFS(const CHAR *elfFileName, LD_MEM_CFG_S *cfg)
{
    if ((elfFileName == NULL) || (cfg == NULL) ||
        (LD_MemConfigCheckBasic(cfg) != LOS_OK)) {
        return LOS_ERRNO_LD_INVALID_ARG;
    }
    LOS_ASSERT(cfg != NULL);
    LOS_ASSERT(cfg->regionNum <= LD_MEM_TYPE_MAX);
    LD_ELF_PHDR *phdrTbl = NULL;
    const LD_ELF_PHDR *phdr = NULL;
    CHAR *realPath = NULL;
    INT32 fd = -1;
    LD_ELF_EHDR ehdr = {{0}};
    size_t dataSize = 0;
    size_t codeSize = 0;
    size_t totalSize = 0;

    if (LD_LoadLock() != LOS_OK) {
        return LOS_NOK;
    }
    if (LD_IsLoaderInit() == FALSE) {
        if (LD_Init() != LOS_OK) {
            goto OUT;
        }
    }
    realPath = LD_FilePathGet(elfFileName);
    if (realPath == NULL) {
        goto OUT;
    }
    fd = LD_DlSoFileOpen(realPath);
    if (fd < 0) {
        goto OUT;
    }
    /* Read & check the elf header */
    if (LD_DlReadElfHeader(fd, &ehdr) != LOS_OK) {
        goto OUT;
    }
    if (LD_SoHdrVerify(&ehdr) != LOS_OK) {
        PRINT_ERR("So Elf head Error!\n");
        goto OUT;
    }
    phdrTbl = LOS_MemAlloc(g_dynloadHeap[GET_MEM_POOL_ID], ehdr.elfPhNum * sizeof(LD_ELF_PHDR));
    if (phdrTbl == NULL) {
        goto OUT;
    }
    /* Read program header */
    if (LD_DlReadProgramHeader(fd, phdrTbl, ehdr.elfPhoff, ehdr.elfPhNum) != LOS_OK) {
        goto OUT;
    }

#ifdef LOSCFG_BOX
    UINTPTR phdrAlign = 0;
    if (LD_LoadSegmentsAlignGet(phdrTbl, ehdr->elfPhNum, &phdrAlign) != LOS_OK) {
        goto OUT;
    }
#endif

    for (UINT32 phdrIdx = 0; phdrIdx < ehdr.elfPhNum; phdrIdx++) {
        phdr = &phdrTbl[phdrIdx];
        if (phdr->type != LD_PT_LOAD) {
            continue;
        }
        if (phdr->flags == (LD_PF_R | LD_PF_W)) {
            dataSize += phdr->memSize;
            dataSize = LOS_Align(dataSize, phdr->align);
        } else {
            codeSize += phdr->memSize;
            codeSize = LOS_Align(codeSize, phdr->align);
        }
    }
#ifdef LOSCFG_BOX
    totalSize = LD_DynAlignSizeGet(LoadTypeGet(cfg), phdrAlign, &codeSize, &dataSize);
#else
    totalSize = LD_DynAlignSizeGet(LoadTypeGet(cfg), &codeSize, &dataSize);
#endif
    /* save result to user config structure */
    LD_DynSizeInfoUpdate(cfg, codeSize, dataSize, totalSize);
    (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], realPath);
    (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], phdrTbl);
    (VOID)close(fd);
    LD_LoadUnlock();
    return LOS_OK;
OUT:
    LD_LoadUnlock();
    if (phdrTbl != NULL) {
        (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], phdrTbl);
    }
    if (realPath != NULL) {
        (VOID)LOS_MemFree(g_dynloadHeap[GET_MEM_POOL_ID], realPath);
    }
    (VOID)close(fd);
    return LOS_NOK;
}
#endif

#endif /* LOSCFG_KERNEL_DYNLOAD_DYN */
