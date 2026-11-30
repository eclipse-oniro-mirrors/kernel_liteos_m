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

#ifdef __cplusplus
extern "C" {
#endif

#define LOSCFG_SID_NAME_MAX_LEN 16

#define LOS_MOD_SEC                      0x2B
#define LOS_ERRNO_SEC_INVALID_BOXID      LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x00)
#define LOS_ERRNO_SEC_INVALID_SID        LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x01)
#define LOS_ERRNO_SEC_PERM_DENIED        LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x02)
#define LOS_ERRNO_SEC_SIDLIST_FULL       LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x03)
#define LOS_ERRNO_SEC_INVALID_SIDMODULE  LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x04)
#define LOS_ERRNO_SEC_RESOURCE_NONE      LOS_ERRNO_OS_ERROR(LOS_MOD_SEC, 0x09)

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
#define LOSCFG_KERNEL_SID_LIMIT         (OS_KSID_MUX_LIMIT + OS_KSID_SEM_LIMIT + \
                                         OS_KSID_QUE_LIMIT + OS_KSID_EVT_LIMIT + \
                                         OS_KSID_COND_LIMIT)

#define LOSCFG_USR_THREAD_KERNEL_STACK_SIZE 0x400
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
extern UINT32 OsEntityOwnerGetBySid(UINT32 sId);

STATIC INLINE VOID OsSIdRegModuleHandle(UINT32 type, UINT16 boxId, const SIdModuleHandle *handle)
{
    (VOID)type;
    (VOID)boxId;
    (VOID)handle;
}

#ifdef __cplusplus
}
#endif

#endif /* LOS_SEC_PRI_H */
