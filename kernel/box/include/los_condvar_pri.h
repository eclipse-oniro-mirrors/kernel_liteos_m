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

#ifndef _LOS_CONDVAR_PRI_H
#define _LOS_CONDVAR_PRI_H

#include "los_typedef.h"
#include "los_list.h"
#include "los_event.h"
#include "los_sec_pri.h"

#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_IPC_CONDVAR)

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#define LOS_MOD_COND                      0x2C

#define LOS_ERRNO_COND_READ_IN_INTERRUPT  LOS_ERRNO_OS_ERROR(LOS_MOD_COND, 0x00)
#define LOS_ERRNO_COND_PTR_NULL           LOS_ERRNO_OS_ERROR(LOS_MOD_COND, 0x01)
#define LOS_ERRNO_COND_SHOULD_NOT_DESTORY LOS_ERRNO_OS_ERROR(LOS_MOD_COND, 0x02)
#define LOS_ERRNO_COND_MAX_NUM_LIMIT      LOS_ERRNO_OS_ERROR(LOS_MOD_COND, 0x03)
#define LOS_ERRNO_COND_INVAL_ADDR         LOS_ERRNO_OS_ERROR(LOS_MOD_COND, 0x04)
#define LOS_ERRNO_COND_INIT_SID           LOS_ERRNO_OS_ERROR(LOS_MOD_COND, 0x05)
#define LOS_ERRNO_COND_DEL_SID_OBJ        LOS_ERRNO_OS_ERROR(LOS_MOD_COND, 0x06)
#define LOS_ERRNO_COND_NOT_OWNER_PEND     LOS_ERRNO_OS_ERROR(LOS_MOD_MUX, 0x07)

#define GET_COND_EVENT_LIST(ptr) LOS_DL_LIST_ENTRY(ptr, EVENT_CB_S, stEventList)

    /* EVENT_CB_S MUST stay first; condCBId holds the pool index until create binds it */
typedef struct {
    EVENT_CB_S eventNode;
    UINT32 condCBId;
    INT32 count;
    INT32 value;
} LosCondVarCB;

extern LosCondVarCB *g_osAllCond;

extern UINT32 OsCondInit(VOID);

extern UINT32 OsBoxCondInit(EntityObj *entityList, LosCondVarCB *condList,
                            UINT32 listLen, UINT16 boxId);
extern UINT32 OsBoxCondListInit(UINT16 boxId);

extern UINT32 OsCondVarCreate(UINT32 *sId);
extern UINT32 OsCondVarDelete(UINT32 sId);
extern UINT32 OsCondVarSignal(UINT32 sId, BOOL isBroadcast);
extern UINT32 OsCondVarWait(UINT32 sId, UINT32 mutexId, UINT32 absTicks);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* LOSCFG_BOX && LOSCFG_BASE_IPC_CONDVAR */

#endif /* _LOS_CONDVAR_PRI_H */
