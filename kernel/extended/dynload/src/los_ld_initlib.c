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

#include "los_ld_initlib_pri.h"
#include "los_ld_elflib.h"
#include "los_ld_symlib_pri.h"
#include "los_ld_modulelib_pri.h"
#include "los_ld_commlib_pri.h"
#include "los_ld_dllib_pri.h"
#include "los_ld_macro_pri.h"
#include "los_memory.h"
#include "los_hwi.h"
#include "los_mux.h"
#include "los_init.h"

#ifdef LOSCFG_COMPILER_ICCARM
#pragma section = LOS_HAL_TABLE_SECTION(dynload_gsymbol)
#define DYNLOAD_MAP_DATA_START  LOS_HAL_TABLE_BEGIN(dynload_gsymbol)
#define DYNLOAD_MAP_DATA_END    LOS_HAL_TABLE_END(dynload_gsymbol)
#else
LOS_HAL_TABLE_BEGIN(g_dynloadGlobalSymbolBegin, dynload_gsymbol);
LOS_HAL_TABLE_END(g_dynloadGlobalSymbolEnd, dynload_gsymbol);
#define DYNLOAD_MAP_DATA_START  &g_dynloadGlobalSymbolBegin
#define DYNLOAD_MAP_DATA_END    &g_dynloadGlobalSymbolEnd
#endif

LOS_DL_LIST g_dlLoadQueue[LD_MEM_POOL_NUM];
LOS_DL_LIST g_dlRelocQueue[LD_MEM_POOL_NUM];

/* queue lockers are per-owner: one per pool, created by this pool's LD_Init
 * and deleted by this pool's LOS_LdDestroy - always the current pool's slot */
UINT32 g_dlLoadQueueLocker[LD_MEM_POOL_NUM];
UINT32 g_dlRelocQueueLocker[LD_MEM_POOL_NUM];

/* module management: per-owner pools, indexed [ownerId][moduleId]
 * (ownerId: box id, or LD_SYS_MEM_POOL = box count = the last slot, for kernel) */
LOS_DL_LIST g_freeHandleList[LD_MEM_POOL_NUM];
DynModuleInfo g_sysModuleInfo[LD_MEM_POOL_NUM][N_MAX_MODULES];

/* a handler contains symbols defined by OS - one per owner pool; the slot is
 * also that pool's "loader initialized" flag (NULL = not initialized yet) */
STATIC DynModuleInfo *g_osSymtblModuleHandler[LD_MEM_POOL_NUM] = {NULL};

/* per-owner dynload heaps (a single kernel slot without box isolation) */
LITE_OS_SEC_BSS VOID *g_dynloadHeap[LD_MEM_POOL_NUM];
STATIC UINT8 *g_osDynloadHeap = NULL;
/* per-owner load locks, created at boot (entries take the lock before any
 * init check, so the locks must exist before the first user of any pool) */
STATIC UINT32 g_loadLocker[LD_MEM_POOL_NUM];

LITE_OS_SEC_TEXT_MINOR UINT32 LD_DlLoadQueueLockerInit(VOID)
{
    if (g_dlLoadQueueLocker[GET_MEM_POOL_ID] != 0) {
        return LOS_OK;
    }
    return LOS_MuxCreate(&g_dlLoadQueueLocker[GET_MEM_POOL_ID]);
}

LITE_OS_SEC_TEXT_MINOR VOID LD_DlLoadQueueLockerDel(VOID)
{
    UINT32 ret;
    ret = LOS_MuxDelete(g_dlLoadQueueLocker[GET_MEM_POOL_ID]);
    if (ret != LOS_OK) {
        PRINT_ERR("%s err:0x%x\n", __FUNCTION__, ret);
    }
}

LITE_OS_SEC_TEXT_MINOR VOID LD_DlLoadQueueInit(VOID)
{
    /* per-owner: only the current pool's queue element */
    LOS_ListInit(&g_dlLoadQueue[GET_MEM_POOL_ID]);
}

LITE_OS_SEC_TEXT_MINOR UINT32 LD_DlRelocQueueLockerInit(VOID)
{
    if (g_dlRelocQueueLocker[GET_MEM_POOL_ID] != 0) {
        return LOS_OK;
    }
    return LOS_MuxCreate(&g_dlRelocQueueLocker[GET_MEM_POOL_ID]);
}

LITE_OS_SEC_TEXT_MINOR VOID LD_DlRelocQueueLockerDel(VOID)
{
    UINT32 ret;
    ret = LOS_MuxDelete(g_dlRelocQueueLocker[GET_MEM_POOL_ID]);
    if (ret != LOS_OK) {
        PRINT_ERR("%s err:0x%x\n", __FUNCTION__, ret);
    }
}

LITE_OS_SEC_TEXT_MINOR VOID LD_DlRelocQueueInit(VOID)
{
    /* per-owner: only the current pool's queue element */
    LOS_ListInit(&g_dlRelocQueue[GET_MEM_POOL_ID]);
}

LITE_OS_SEC_TEXT_MINOR VOID LD_InitHandler(DynModuleInfo *moduleHandle)
{
    (VOID)memset(moduleHandle, 0, sizeof(DynModuleInfo));

    LOS_ListInit(&moduleHandle->manageList);
    LOS_ListInit(&moduleHandle->comSymInfoList);
}

/* per-owner: initialize only the CURRENT pool's handle row (an init re-run
 * for another pool must never re-init an in-use pool's free list) */
LITE_OS_SEC_TEXT_MINOR STATIC VOID LD_ModuleInfoInit(VOID)
{
    UINT32 idx;
    UINT32 intSave;
    UINT32 poolId = GET_MEM_POOL_ID;
    DynModuleInfo *moduleHandle = NULL;

    intSave = LOS_IntLock();
    LOS_ListInit(&g_freeHandleList[poolId]);
    for (idx = 0; idx < N_MAX_MODULES; ++idx) {
        moduleHandle = GET_MODULE_BY_ID(poolId, idx);
        LD_InitHandler(moduleHandle);
        LOS_ListAdd(&g_freeHandleList[poolId], &moduleHandle->manageList);
    }
    LOS_IntRestore(intSave);
}

/* per-owner: "the CURRENT pool is initialized" (its OS symtab pseudo module
 * has been built); the symtbl slot doubles as the per-pool init flag */
LITE_OS_SEC_TEXT_MINOR BOOL LD_IsLoaderInit(VOID)
{
    return (g_osSymtblModuleHandler[GET_MEM_POOL_ID] != NULL);
}

LITE_OS_SEC_TEXT_MINOR STATIC INT32 LD_BuildOSSymtbl(const CHAR *elfFileName)
{
    SymbolManage *symManage = NULL;
    DynModuleInfo *moduleHandle = LD_ModuleHandleAlloc(elfFileName);
    if (moduleHandle == NULL) {
        return LOS_NOK;
    }
    symManage = &moduleHandle->symManage;

    SET_LOADED(moduleHandle);
    INC_SOHEAD(moduleHandle);
    moduleHandle->refCnt = 1;
    moduleHandle->type = ET_SO;
    g_osSymtblModuleHandler[GET_MEM_POOL_ID] = moduleHandle;

    symManage->symTotalNum = (((UINTPTR)DYNLOAD_MAP_DATA_END) - ((UINTPTR)DYNLOAD_MAP_DATA_START)) /
                             sizeof(LDSymbol);
    symManage->symNum = symManage->symTotalNum;
    if (symManage->symTotalNum != 0) {
        symManage->symTbl = DYNLOAD_MAP_DATA_START;
    }
    symManage->strTotalLen = 0;
    symManage->strLen = 0;
    symManage->strTbl = NULL;

    return LOS_OK;
}

LITE_OS_SEC_TEXT_MINOR UINT32 LD_LoadLock(VOID)
{
    UINT32 ret;

    ret = LOS_MuxPend(g_loadLocker[GET_MEM_POOL_ID], LOS_WAIT_FOREVER);
    if (ret != LOS_OK) {
        PRINT_ERR("loadlock err, 0x%x\n", ret);
    }
    return ret;
}

LITE_OS_SEC_TEXT_MINOR VOID LD_LoadUnlock(VOID)
{
    (VOID)LOS_MuxPost(g_loadLocker[GET_MEM_POOL_ID]);
}

/* boot-time: create the per-owner load locks up front (entries take the lock
 * before any init check, so the locks must exist before the first user) */
LITE_OS_SEC_TEXT_MINOR UINT32 LD_LoadLockerInit(VOID)
{
    UINT32 poolId;

    for (poolId = 0; poolId < LD_MEM_POOL_NUM; ++poolId) {
        if ((LOS_MuxCreate(&g_loadLocker[poolId]) != LOS_OK) ||
            (LOS_MuxCreate(&g_dlLoadQueueLocker[poolId]) != LOS_OK) ||
            (LOS_MuxCreate(&g_dlRelocQueueLocker[poolId]) != LOS_OK)) {
            (VOID)LOS_MuxDelete(g_loadLocker[poolId]);
            (VOID)LOS_MuxDelete(g_dlLoadQueueLocker[poolId]);
            (VOID)LOS_MuxDelete(g_dlRelocQueueLocker[poolId]);
            while (poolId > 0) {
                --poolId;
                (VOID)LOS_MuxDelete(g_loadLocker[poolId]);
                (VOID)LOS_MuxDelete(g_dlLoadQueueLocker[poolId]);
                (VOID)LOS_MuxDelete(g_dlRelocQueueLocker[poolId]);
            }
            return LOS_NOK;
        }
    }
    return LOS_OK;
}

BOOL CheckDynNxHeap(VOID)
{
    return (g_dynloadHeap[LD_SYS_MEM_POOL] == (VOID *)g_osDynloadHeap);
}

/* The current owner's dynload heap; a NULL slot lazily takes the defaults
 * (kernel -> system heap, box -> its mem pool), LOS_DynMemPoolSet wins. */
LITE_OS_SEC_TEXT_MINOR STATIC VOID *LD_DynloadHeapGet(VOID)
{
    UINT32 poolId = GET_MEM_POOL_ID;

    if (poolId == LD_SYS_MEM_POOL) {
        if (g_osDynloadHeap == NULL) {
            g_osDynloadHeap = (UINT8 *)m_aucSysMem1;
        }
        if (g_dynloadHeap[poolId] == NULL) {
            g_dynloadHeap[poolId] = (VOID *)g_osDynloadHeap;
        }
        return g_dynloadHeap[poolId];
    }
#ifdef LOSCFG_BOX
    if (g_dynloadHeap[poolId] == NULL) {
        g_dynloadHeap[poolId] = ((g_boxCBArr != NULL) &&
                                 (g_boxCBArr[poolId].layout[0].boxMemPoolAddr != NULL)) ?
                                g_boxCBArr[poolId].layout[0].boxMemPoolAddr : NULL;
    }
#endif
    return g_dynloadHeap[poolId];
}

LITE_OS_SEC_TEXT_MINOR INT32 LD_Init(VOID)
{
    const CHAR *name = "dynload_global_symbol_table_name";
    UINT32 poolId = GET_MEM_POOL_ID;

    if (LD_IsLoaderInit() == TRUE) {
        return LOS_OK;
    }
    if (g_osDynloadHeap == NULL) {
        g_osDynloadHeap = (UINT8 *)m_aucSysMem1;
    }

    /* Per-owner heap default for the CURRENT pool only (see LD_DynloadHeapGet). */
    (VOID)LD_DynloadHeapGet();

    LD_ModuleInfoInit();

    if (LD_DlLoadQueueLockerInit() != LOS_OK) {
        goto LOAD_ERR;
    }

    if (LD_DlRelocQueueLockerInit() != LOS_OK) {
        goto RELOC_ERR;
    }

    LD_DlLoadQueueInit();
    LD_DlRelocQueueInit();

    g_osSymtblModuleHandler[poolId] = (DynModuleInfo *)1;

    if (LD_BuildOSSymtbl(name) != LOS_OK) {
        goto LOS_ERREND;
    }

    return LOS_OK;

LOS_ERREND:
    LD_DlRelocQueueLockerDel();
RELOC_ERR:
    LD_DlLoadQueueLockerDel();
LOAD_ERR:
    /* allow a retry: this pool stays "not initialized" */
    g_osSymtblModuleHandler[poolId] = NULL;
    return LOS_NOK;
}

/*
 * Tear down the CURRENT owner's loader slice (per-pool): unload this pool's
 * modules (its OS symtab pseudo module included), delete its queue lockers,
 * clear its heap slot and owner bookkeeping. Other pools are untouched; to
 * bring the whole system down every owner calls this from its own context.
 * The per-pool load locks are boot-created and survive; the next load on
 * this pool lazily re-initializes it.
 */
LITE_OS_SEC_TEXT_MINOR VOID LOS_LdDestroy(VOID)
{
    UINT32 idx;
    UINT32 poolId = GET_MEM_POOL_ID;
    DynModuleInfo *moduleHandle = NULL;

    if (LD_LoadLock() != LOS_OK) {
        return;
    }
#if defined(LOSCFG_DYNLOAD_REL_FROM_FS) || defined(LOSCFG_DYNLOAD_DYN_FROM_FS) || \
    defined(LOSCFG_DYNLOAD_DYN_FROM_FS_STATIC)
    OsPathDelete();
#endif
    if (LD_IsLoaderInit() == FALSE) {
        goto ERROUT;
    }

    LD_DlLoadQueueLockerDel();
    LD_DlRelocQueueLockerDel();

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    LD_BoxMemProtReset(GET_DL_INFO(poolId)->moduleHandle);
#elif !defined(LOSCFG_BOX)
    (VOID)ArchDynloadPrepare();
#endif

    for (idx = 0; idx < N_MAX_MODULES; ++idx) {
        moduleHandle = GET_MODULE_BY_ID(poolId, idx);
        if (!IS_TAKEN(moduleHandle) || !IS_LOADED(moduleHandle)) {
            continue;
        }

        if (moduleHandle->type == ET_OBJ) {
            (VOID)LD_ModuleUnload(moduleHandle);
            continue;
        }

        if (!IS_SOHEAD(moduleHandle)) {
            continue;
        }

        do {
            if (LD_ModuleUnload(moduleHandle) != LOS_OK) {
                PRINT_ERR("%s failed\n", __FUNCTION__);
                break;
            }
        } while (moduleHandle->refCnt);
    }

    g_osSymtblModuleHandler[poolId] = NULL;
    g_dynloadHeap[poolId] = NULL;

ERROUT:
    LD_LoadUnlock();
}

LITE_OS_SEC_TEXT_INIT_LEVEL_ONE UINT32 OsDynloadInit(VOID)
{
    return LD_LoadLockerInit();
}
