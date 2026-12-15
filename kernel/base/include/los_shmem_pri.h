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

/* Private definitions of the BOX shared-memory module; empty unless LOSCFG_BASE_IPC_SHMEM is on. */
#ifndef LOS_SHMEM_PRI_H
#define LOS_SHMEM_PRI_H

#include "los_typedef.h"
#include "los_list.h"

#ifdef LOSCFG_BASE_IPC_SHMEM

#include "los_shmem.h"
#include "los_sec_pri.h"
#include "los_box_pri.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SH_MEM_ACCESS_UNINT                (UINT32)0
#define SH_MEM_BITMAT_SIZE                 (UINT32)32
#define SH_MEM_BITMAP_SIZE                 ((((UINT32)LOSCFG_BASE_BOX_MAX_LIMIT - (UINT32)1) / SH_MEM_BITMAT_SIZE) + \
                                           (UINT32)1)
#define SH_MEM_GET_BOXID(value)            (((UINT32)(value) >> (UINT32)16) & (UINT32)0xFFFF)
#define SH_MEM_GET_ACCESS_FLAG(value)      ((UINT32)(value) & (UINT32)0xFFFF)
#define SH_MEM_SET_ACCESS_FLAG(boxId, accessFlag) (((UINT32)(boxId) << (UINT32)16) | (UINT32)(accessFlag))

/* Managed permission mode: the owner grants access box by box through LOS_SIdGrant(). */
#define OS_SHMEM_PERM_MODE                 OS_MANAGED_RESOURCE

/* The shared memory is carved out of the creating box's heap. */
#define OS_MEM_POOL_INDEX                  0

/* This kernel keeps no per-box resource counter. */
#define RESOURCE_TYPE_SHM                  0U
#define OS_CHECK_REMAIN_RESOURCE(boxCB, type)  ((VOID)(boxCB), (VOID)(type))

typedef struct {
    VOID *shMem;
    UINT32 shmSize;
    LOS_DL_LIST shmList;
    UINT32 shMemId;
    UINT32 attachBitMap[SH_MEM_BITMAP_SIZE];
    UINT32 accessFlag;
} LosShMemCB, *LosShMemCBPtr;

#define GET_SHM_LIST(ptr) LOS_DL_LIST_ENTRY(ptr, LosShMemCB, shmList)

#ifndef LOSCFG_ARCH_RISCV32
extern VOID OsSetShMemRegion(UINTPTR startAddr, UINTPTR endAddr);
extern VOID OsResetShMemRegion(VOID);
#endif

extern UINT32 OsShMemInit(EntityObj *entityList, LosShMemCB *smList, UINT32 listLen, UINT16 boxId);
extern UINT32 OsShMemListInit(UINT16 boxId);
extern UINT32 OsShmDetach(LosTaskCB *task);
extern VOID OsGetShmFreeList(const LosBoxCB *boxCB, LOS_DL_LIST **freeList);

#ifdef __cplusplus
}
#endif

#endif /* LOSCFG_BASE_IPC_SHMEM */
#endif /* LOS_SHMEM_PRI_H */
