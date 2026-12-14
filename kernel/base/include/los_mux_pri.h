/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#ifndef _LOS_MUX_PRI_H
#define _LOS_MUX_PRI_H

#include "los_mux.h"
#include "los_task_pri.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */
#ifdef LOSCFG_BOX
typedef struct {
    union {
        UINT32 value;
        struct {
            UINT8 protocol;
            UINT8 prioceiling;
            UINT8 type;
            UINT8 reserved;
        };
    };
} MuxAttr;
#endif

#define MUX_SCHEDULE    0x01
#define MUX_NO_SCHEDULE 0x02

struct LosMuxCB {
    LOS_DL_LIST muxList; /* Mutex linked list */
    LosTaskCB *owner;    /* The current thread that is locking a mutex */
    UINT16 muxCount;     /* Times of locking a mutex */
    UINT8 muxStat;       /* State LOS_UNUSED, LOS_USED */
    UINT32 muxId;        /* Handle ID */
    UINT16 priority;     /* D23: keep for POSIX pthread PRIO_PROTECT/INHERIT */
#ifdef LOSCFG_BASE_IPC_MUX_CREATOR
    UINTPTR creator;     /* Mutex creator address */
#endif
#ifdef LOSCFG_BOX
    MuxAttr muxAttr;
#endif
};

/* Mutex global array address, which can be obtained by using a handle ID. */
extern LosMuxCB *g_osAllMux;

#ifdef LOSCFG_BASE_CORE_SYS_RES_CHECK
/* COUNT | INDEX  split bit */
#define MUX_SPLIT_BIT 16
/* Set the mutex id */
#define SET_MUX_ID(count, muxId)    (((count) << MUX_SPLIT_BIT) | (muxId))
#define GET_MUX_INDEX(muxId)        ((muxId) & ((1U << MUX_SPLIT_BIT) - 1))
#define GET_MUX_COUNT(muxId)        ((muxId) >> MUX_SPLIT_BIT)
#else
#define GET_MUX_INDEX(muxId)        (muxId)
#endif

/* Obtain the pointer to a mutex object of the mutex that has a specified handle. */
#define GET_MUX(muxId)              (((LosMuxCB *)g_osAllMux) + GET_MUX_INDEX(muxId))

/* Obtain the pointer to the owner of the muxBaseCB. */
#define GET_MUX_OWNER(muxBaseCB) ((LosTaskCB *)((muxBaseCB)->owner))

extern UINT32 OsMuxInit(VOID);
extern UINT32 OsMuxPendOp(LosTaskCB *runTask, MuxBaseCB *muxPended, UINT32 timeout);
extern UINT32 OsMuxPostOp(LosTaskCB *runTask, MuxBaseCB *muxPosted);
/* D23: keep exported for POSIX pthread PRIO_PROTECT/INHERIT */
extern VOID OsMuxBitmapRestore(const LosTaskCB *runTask, LosTaskCB *owner);
extern VOID OsMuxPostOpSub(LosTaskCB *runTask, MuxBaseCB *muxPosted);
#ifdef LOSCFG_BASE_IPC_MUX_CREATOR
VOID OsMuxCreatorSet(LosMuxCB *mux, UINTPTR creator);
VOID OsMuxCreatorClear(LosMuxCB *mux);
#endif

#ifdef LOSCFG_BOX
/* ---- BOX: SID-based mux module ----
 * Handles become sIds without changing the public los_mux.h API: kernel
 * muxes carry the LOS_KERNEL_SID_HEAD box id, box muxes the owning box id;
 * the module core (pend/post ops) is unchanged. Implemented across
 * los_mux.c (the create/delete/pend/post seams) and los_mux_box.c (per-box
 * pools). */
#include "los_sec_pri.h"

extern LOS_DL_LIST g_unusedMuxList;
extern LOS_DL_LIST g_boxFreeMuxList[LOSCFG_BASE_BOX_MAX_LIMIT];
extern EntityObj *g_kernelMuxEntity;

/* implemented in los_mux_box.c */
extern UINT32 OsBoxMuxInit(EntityObj *entityList, LosMuxCB *muxList, UINT32 listLen, UINT16 boxId);
extern UINT32 OsBoxMuxListInit(UINT16 boxId);
extern VOID OsGetMuxFreeList(const LosBoxCB *boxCB, LOS_DL_LIST **freeList);
extern UINT32 OsMuxCreate(UINT32 *sId, UINT32 attr);
extern UINT32 OsMuxGetCB(UINT32 sId, LosMuxCB **muxCreated);
extern UINT32 OsMuxSetAttr(UINT32 sId, UINT32 proType, UINT32 propValue);

/* refs' self-locking wrapper (the caller-locked OsMuxGetCB is the other
 * spelling). The condvar needs this one: OsCondVarWait resolves the mutex
 * outside its own lock hold. */
extern UINT32 OsMuxGetCBLocked(UINT32 sId, LosMuxCB **muxCreated);
extern UINT32 LOS_MuxHeld(UINT32 sId);

#ifndef LOS_ERRNO_MUX_INVAL_ATTR
#define LOS_ERRNO_MUX_INVAL_ATTR   LOS_ERRNO_MUX_INVALID
#endif

enum {
    OS_MUX_PROP_MUX_TYPE = 0,
    OS_MUX_PROP_MUX_PRIO = 1,
    OS_MUX_PROP_MUX_PROTOCOL = 2,
    OS_MUX_PROP_TYPE_MAX = 3,
};

enum {
    MUX_PROT_NONE = 0,
    MUX_PROT_PRIO_INHERIT = 1,
    MUX_PROT_PRIO_PROTECT = 2,
    MUX_PROT_VAL_MAX = 3,
};

#define OS_MUX_PROT_PRIO_NONE   MUX_PROT_NONE
#define OS_MUX_PROT_PRIO_INHERIT MUX_PROT_PRIO_INHERIT
#define OS_MUX_PROT_PRIO_PROTECT MUX_PROT_PRIO_PROTECT

enum {
    MUX_TYPE_NORMAL = 0,
    MUX_TYPE_RECURSIVE = 1,
    MUX_TYPE_ERRORCHECK = 2,
    MUX_TYPE_VAL_MAX = 3,
};

#define OS_MUX_TYPE_NORMAL  ((UINT32)MUX_TYPE_NORNAL << 16)
#define OS_MUX_TYPE_RECURSIVE ((UINT32)MUX_TYPE_RECURSIVE << 16)
#define OS_MUX_TYPE_ERRORCHECK ((UINT32)MUX_TYPE_ERRORCHECK << 16)

LITE_OS_SEC_TEXT STATIC INLINE BOOL OsMuxErrorCheckFlag(const LosMuxCB *muxCB)
{
    return (muxCB->muxAttr.type == (UINT8)MUX_TYPE_ERRORCHECK) ? TRUE : FALSE;
}

LITE_OS_SEC_TEXT STATIC INLINE BOOL OsMuxRecursiveFlag(const LosMuxCB *muxCB)
{
    return (muxCB->muxAttr.type == (UINT8)MUX_TYPE_RECURSIVE) ? TRUE : FALSE;
}

LITE_OS_SEC_TEXT STATIC INLINE BOOL OsMuxPrioProtectFlag(const LosMuxCB *muxCB)
{
    return (muxCB->muxAttr.protocol == (UINT8)MUX_PROT_PRIO_PROTECT) ? TRUE : FALSE;
}

LITE_OS_SEC_TEXT STATIC INLINE BOOL OsMuxPrioInheritFlag(const LosMuxCB *muxCB)
{
    return (muxCB->muxAttr.protocol == (UINT8)MUX_PROT_PRIO_INHERIT) ? TRUE : FALSE;
}
#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _LOS_MUX_PRI_H */
