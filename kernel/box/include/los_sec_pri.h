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

#ifndef LOS_SEC_PRI_H
#define LOS_SEC_PRI_H

#include "los_typedef.h"
#include "los_list.h"
#include "los_singly_list_pri.h"
#include "los_error.h"
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LOSCFG_SID_NAME_MAX_LEN 16

#define LOS_MOD_SEC                      0x2B
/**
 * @ingroup los_sec
 * SID error code: The box ID encoded in the SId is out of range.
 *
 * Value: 0x02002B00
 *
 * Solution: Pass an SId issued by the SID module.
 */
#define LOS_ERRNO_SEC_INVALID_BOXID      LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x00)

/**
 * @ingroup los_sec
 * SID error code: The SId fails validation (never issued, or already
 * released).
 *
 * Value: 0x02002B01
 *
 * Solution: Use an SId returned by the create family of the same module.
 */
#define LOS_ERRNO_SEC_INVALID_SID        LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x01)

/**
 * @ingroup los_sec
 * SID error code: The caller's domain is not the owner of the resource.
 *
 * Value: 0x02002B02
 *
 * Solution: Operate only on resources the current box (or the kernel) owns.
 */
#define LOS_ERRNO_SEC_PERM_DENIED        LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x02)

/**
 * @ingroup los_sec
 * SID error code: The entity's user SId list has no free slot left.
 *
 * Value: 0x02002B03
 *
 * Solution: Release unused SIds or raise the pool limits.
 */
#define LOS_ERRNO_SEC_SIDLIST_FULL       LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x03)

/**
 * @ingroup los_sec
 * SID error code: The SId's module type does not match the requested module.
 *
 * Value: 0x02002B04
 *
 * Solution: Pass the SId to the API of the module that created it.
 */
#define LOS_ERRNO_SEC_INVALID_SIDMODULE  LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x04)


/**
 * @ingroup los_sec
 * SID error code: The permission operation is not allowed for this module.
 * Grant/DeGrant needs a managed module; GrantAll refuses a private module.
 *
 * Value: 0x02002B05
 *
 * Solution: Grant only resources of a managed module, and keep private ones to their owner.
 */
#define LOS_ERRNO_SEC_INVALID_PERM_OP    LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x05)

/**
 * @ingroup los_sec
 * SID error code: No entity is bound to the SId (resource not found).
 *
 * Value: 0x02002B09
 *
 * Solution: Create the resource first, or re-check the SId.
 */
#define LOS_ERRNO_SEC_RESOURCE_NONE      LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x09)

#ifdef LOSCFG_BASE_IPC_PERM
#define OS_PUBLIC_RESOURCE               0U
#define OS_PRIVATE_RESOURCE              1U
#define OS_MANAGED_RESOURCE              2U

#define OS_BITMAP_SIZE                   8U
#define OS_SID_IS_PERMITTED(entityObj, boxId) ((entityObj)->permList[(boxId) / OS_BITMAP_SIZE] & \
    ((UINT8)1 << ((boxId) % OS_BITMAP_SIZE)))
#define OS_SID_GRANT(entityObj, boxId)  ((entityObj)->permList[(boxId) / OS_BITMAP_SIZE] |= \
    (UINT8)((UINT8)1 << ((boxId) % OS_BITMAP_SIZE)))
#define OS_SID_DEGRANT(entityObj, boxId) ((entityObj)->permList[(boxId) / OS_BITMAP_SIZE] &= \
    (UINT8)(~(UINT8)((UINT8)1 << ((boxId) % OS_BITMAP_SIZE))))
#endif

enum {
#ifdef LOSCFG_BASE_IPC_MUX
    LOS_SID_TYPE_MUX,
#endif
#ifdef LOSCFG_BASE_IPC_SEM
    LOS_SID_TYPE_SEM,
#endif
#ifdef LOSCFG_BASE_IPC_QUEUE
    LOS_SID_TYPE_QUE,
#endif
#ifdef LOSCFG_BASE_IPC_EVENT
    LOS_SID_TYPE_EVT,
#endif
#ifdef LOSCFG_BASE_IPC_CONDVAR
    LOS_SID_TYPE_COND,
#endif
#ifdef LOSCFG_BASE_IPC_SHMEM
    LOS_SID_TYPE_SHM,
#endif
    LOS_SID_MOD_NUM
};

#define OS_AUTO_SID_BIT                 0x80000000U
#define LOS_KERNEL_SID_HEAD             0x7FU
#define OS_SID_BOXID_MASK               0x7F000000U
#define OS_SID_TYPE_MASK                0x00F00000U
#define OS_SID_ARRAY_MASK               0x000FFC00U
#define OS_SID_BIT_SIZE                 8U
#define OS_SID_BITMAP_SIZE              ((((UINT32)LOSCFG_BASE_BOX_MAX_LIMIT - (UINT32)1) / (UINT32)OS_SID_BIT_SIZE) + (UINT32)1)

#define OS_SID_RES_DESTROYED            0U
#define OS_SID_RES_UNDESTROYED          1U

#define OS_SID_BOX_SHIFT                24U
#define OS_SID_TYPE_SHIFT               20U
#define OS_SID_ARRAY_SHIFT              10U
#define OS_GET_SID_BOXID(sId)           (UINT16)(((sId) & OS_SID_BOXID_MASK) >> OS_SID_BOX_SHIFT)
#define OS_GET_SID_TYPE(sId)            (((sId) & OS_SID_TYPE_MASK) >> OS_SID_TYPE_SHIFT)
#define OS_SID_BID_IS_KER(sId)          (OS_GET_SID_BOXID(sId) == LOS_KERNEL_SID_HEAD)

/* sId: bit31 auto | 30..24 boxId (0x7F kernel) | 23..20 type | 19..10 pool slot | 9..0 salt */
#define OS_GET_SID_ARRIDX(sId)          (((sId) & OS_SID_ARRAY_MASK) >> OS_SID_ARRAY_SHIFT)

#ifdef LOSCFG_BASE_IPC_MUX
#define OS_KSID_MUX_LIMIT               ((UINT32)LOSCFG_BASE_IPC_MUX_LIMIT)
#else
#define OS_KSID_MUX_LIMIT               0U
#endif
#ifdef LOSCFG_BASE_IPC_SEM
#define OS_KSID_SEM_LIMIT               ((UINT32)LOSCFG_BASE_IPC_SEM_LIMIT)
#else
#define OS_KSID_SEM_LIMIT               0U
#endif
#ifdef LOSCFG_BASE_IPC_QUEUE
#define OS_KSID_QUE_LIMIT               ((UINT32)LOSCFG_BASE_IPC_QUEUE_LIMIT)
#else
#define OS_KSID_QUE_LIMIT               0U
#endif
#if (LOSCFG_BASE_IPC_EVENT == 1)
#define OS_KSID_EVT_LIMIT               ((UINT32)LOSCFG_BASE_IPC_EVENT_LIMIT)
#else
#define OS_KSID_EVT_LIMIT               0U
#endif
#ifdef LOSCFG_BASE_IPC_CONDVAR
#define OS_KSID_COND_LIMIT              ((UINT32)LOSCFG_BASE_IPC_CONDVAR_LIMIT)
#else
#define OS_KSID_COND_LIMIT              0U
#endif
#ifdef LOSCFG_BASE_IPC_SHMEM
#define OS_KSID_SHM_LIMIT               ((UINT32)LOSCFG_BASE_IPC_SHMEM_LIMIT)
#else
#define OS_KSID_SHM_LIMIT               0U
#endif
#define LOSCFG_KERNEL_SID_LIMIT         (OS_KSID_MUX_LIMIT + OS_KSID_SEM_LIMIT + \
                                         OS_KSID_QUE_LIMIT + OS_KSID_EVT_LIMIT + \
                                         OS_KSID_COND_LIMIT + OS_KSID_SHM_LIMIT)

/* Kernel stack of a box task (LosTaskStack.stack below): one trap frame plus
 * the syscall C depth, sized by USER_THREAD_KERNEL_STACK_SIZE (~100 bytes per
 * trap frame on Cortex-M, ~400 on RISC-V with the D extension). */
#define LOSCFG_USR_THREAD_KERNEL_STACK_SIZE LOSCFG_USER_THREAD_KERNEL_STACK_SIZE
#define LOS_TASK_STACK_ALIGN __attribute__((aligned(8)))

typedef struct LosTaskStackTag {
    LOS_TASK_STACK_ALIGN UINT8 stack[LOSCFG_USR_THREAD_KERNEL_STACK_SIZE];
    LOS_DL_LIST pendList;
} LosTaskStack;
#define OS_SID_NAME_MAX_LEN     ((UINT32)LOSCFG_SID_NAME_MAX_LEN)

typedef struct {
    OS_SL_LIST userSIdList;
    CHAR regName[OS_SID_NAME_MAX_LEN];
    UINT16 owner;
#ifdef LOSCFG_BASE_IPC_PERM
    UINT8 permList[OS_SID_BITMAP_SIZE];
#endif
    VOID *moduleData;
} EntityObj;

    /* a slot is free iff sId == 0 */
typedef struct {
    UINT32 sId;
    EntityObj *entity;
    OS_SL_LIST ipcList;
} SIdObj;

#define IS_CURRENT_BOX_RES              0
#define IS_OTHRE_BOX_RES                1

typedef UINT32 (*FuncDestroy)(const VOID *boxCB, const VOID *entityCB, VOID *recoverCB);
typedef struct {
    FuncDestroy destroyCb;
} SIdModuleHandle;

typedef struct {
#ifdef LOSCFG_BASE_IPC_PERM
    UINT32 permType;
#endif
    SIdModuleHandle cbHdl;
    EntityObj *moduleEntityArr;
    UINT32 listSize;
} SIdModule;

extern SIdObj *g_kernelAllSId;
extern VOID OsSIdListInit(VOID);
extern UINT32 OsSIdBoxInit(LOS_DL_LIST *sidOwnerList, LOS_DL_LIST *sidFreeList,
    SIdObj *sIdArr, UINT32 sIdSize);
extern SIdModule *OsSIdModListGet(UINT32 type, UINT16 boxId);
extern UINT32 OsSIdModuleInit(UINT32 moduleType, UINT8 permType,
    EntityObj *entityList, UINT32 listLen, UINT16 boxId);
extern UINT32 OsSIdValidate(UINT32 sId);
extern UINT32 OsSIdOwnerCheck(UINT32 sId);
extern UINT32 OsSIdKernelResClaimCheck(UINT32 sId);
extern UINT32 OsSIdKernelResIntCheck(UINT32 sId);
extern UINT32 OsSIdOwnerAndTypeCheck(UINT32 sId, UINT32 moduleType);
extern UINT32 OsEntityOwnerCheck(const EntityObj *entityObj);
extern UINT32 OsEntityOwnerCheckbySId(UINT32 sId);
extern UINT32 OsEntityOwnerGetBySid(UINT32 sId);
extern UINT32 OsSIdBind(UINT32 type, SIdObj *sIdObj, UINT32 dataCBIdx, VOID *dataCB);
extern UINT32 OsSIdGenObj(UINT32 type, UINT32 dataCBIdx, VOID *dataCB, UINT32 *sId);
extern UINT32 OsSIdObjGet(UINT32 sId, SIdObj **outSIdObj);
extern UINT32 OsSIdGetDataCB(UINT32 sId, UINT32 moduleType, VOID **dataCB);
extern UINT32 LOS_GenSId(UINT32 type);
extern UINT32 LOS_SIdDelete(UINT32 sId);
/* idWidth must match the CB field: a wider read is unaligned and traps */
extern UINT32 OsIpcSecIdNorm(UINT32 *handle, UINT32 sidType, UINT32 idOffset, UINT32 idWidth);
#ifdef LOSCFG_BASE_IPC_QUEUE
extern UINT32 OsQueueSecCreateOut(UINT32 *queueID, VOID *cb, VOID *queueMem,
                                  LOS_DL_LIST *freeList, BOOL isStatic);
#endif
extern VOID OsSIdRecycle(const EntityObj *entityObj, VOID *recoverCB);
extern UINT32 OsSIdObjDel(UINT32 sId);
UINT32 OsSIdRecycleByDestroy(SIdObj *sIdObj, UINT16 boxId, const VOID *boxCB);
extern VOID OsSIdObjDelDo(SIdObj *sIdObj, UINT16 boxId, const VOID *boxCB,
    UINT32 (*recycleCb)(SIdObj *, UINT16, const VOID *));
#ifdef LOSCFG_BASE_IPC_PERM
/* Seeds the permission bitmap of a freshly bound entity from the module's permission mode. */
extern UINT32 OsSIdObjSetPerm(EntityObj *entityObj, UINT16 boxId, UINT32 permType);
#endif

extern VOID OsSIdRegModuleHandle(UINT32 type, UINT16 boxId, const SIdModuleHandle *handle);

#ifdef __cplusplus
}
#endif

#endif /* LOS_SEC_PRI_H */
