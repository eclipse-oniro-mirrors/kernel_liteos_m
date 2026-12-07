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

#ifndef _LOS_EVENT_SID_H
#define _LOS_EVENT_SID_H

#include "los_typedef.h"

#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event.h"
#include "los_sec_pri.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @ingroup los_event
 * Event error code: The event SId pool is exhausted.
 *
 * Value: 0x02001C20
 *
 * Solution: Delete unused events or raise the event SId limits.
 */
#define LOS_ERRNO_EVENT_SEC_MAX_NUM_LIMIT   LOS_ERRNO_OS_ERROR(LOS_MOD_EVENT, 0x20)

/**
 * @ingroup los_event
 * Event error code: The delete path cannot resolve a pool for the SId's box
 * ID, or the pool is empty.
 *
 * Value: 0x02001C22
 *
 * Solution: Delete through the SId returned by LOS_EventCreate.
 */
#define LOS_ERRNO_EVENT_SEC_DEL_SID_OBJ     LOS_ERRNO_OS_ERROR(LOS_MOD_EVENT, 0x22)

/**
 * @ingroup los_event
 * Event error code: The task ID does not resolve to a live pool TCB (out of
 * range, pool mismatch, or unused).
 *
 * Value: 0x02001C23
 *
 * Solution: Pass a task ID returned by the create family.
 */
#define LOS_ERRNO_EVENT_SEC_TSK_INVALID     LOS_ERRNO_OS_ERROR(LOS_MOD_EVENT, 0x23)

/**
 * @ingroup los_event
 * Event error code: The SId's type field is not an event.
 *
 * Value: 0x02001C24
 *
 * Solution: Pass an event SId.
 */
#define LOS_ERRNO_EVENT_SEC_ID_TYPE_INVALID LOS_ERRNO_OS_ERROR(LOS_MOD_EVENT, 0x24)

    /* EVENT_CB_S MUST stay first: &node->eventNode == node (sId pool arithmetic) */
typedef struct {
    EVENT_CB_S eventNode;
    UINT32 eventCBId;
} LosEventCB;

#define OS_EVENT_ID_TYPE_EVENT   0
#define OS_EVENT_ID_TYPE_TASK    1
#define OS_EVENT_ID_TYPE_CURTASK 2

#define OS_EVENT_MODE_RETURN_BEFORE 0
#define OS_EVENT_MODE_RETURN_AFTER  1
#define OS_EVENT_MODE_RETURN_NONE   2

extern UINT32 LOS_TaskEventRead(UINT32 event, UINT32 timeout);

/* callable from any task and from interrupts */
extern UINT32 LOS_TaskEventWrite(UINT32 taskId, UINT32 event);

extern UINT32 OsBoxEventInit(EntityObj *entityList, LosEventCB *evtList,
                             UINT32 listLen, UINT16 boxId);
extern UINT32 OsBoxEventListInit(UINT16 boxId);

extern LosEventCB *g_osAllEvent;

extern UINT32 OsEventInit(VOID);

/* caller owns the scheduler lock */
extern UINT32 OsEventReadSid(PEVENT_CB_S eventCB, UINT32 eventMask, UINT32 mode, UINT32 timeout);
extern UINT32 OsEventWriteLockedSid(PEVENT_CB_S eventCB, UINT32 events, BOOL once, BOOL *needSched);

extern UINT32 LOS_EventCreate(UINT32 *sId);
extern UINT32 LOS_EventDelete(UINT32 sId);
extern UINT32 LOS_EventPollWithSId(UINT32 sId, UINT32 eventMask, UINT32 mode);
extern UINT32 LOS_EventReadWithSId(UINT32 sId, UINT32 eventMask, UINT32 mode, UINT32 timeout);
extern UINT32 LOS_EventWriteWithSId(UINT32 sId, UINT32 events);
extern UINT32 LOS_EventWriteOnceWithSId(UINT32 sId, UINT32 events);
extern UINT32 LOS_EventClearWithSId(UINT32 sId, UINT32 events);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* LOSCFG_BOX && LOSCFG_BASE_IPC_EVENT */

#endif /* _LOS_EVENT_SID_H */
