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

#ifndef _IT_LOS_TRACE_SCN_H
#define _IT_LOS_TRACE_SCN_H

#include "It_los_trace.h"

#if defined(LOSCFG_CORTEX_M_NVIC)
#define TRACE_SCN_TICK_VEC (TRACE_SCN_HWI_VEC_BASE - 1)
#elif defined(__has_include)
#if __has_include("asm/interrupt_config.h")
#include "asm/interrupt_config.h"
#define TRACE_SCN_TICK_VEC ((UINT32)OS_TICK_INT_NUM)
#else
#define TRACE_SCN_TICK_VEC 0xFFFFFFFF
#endif
#else
#define TRACE_SCN_TICK_VEC 0xFFFFFFFF
#endif

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */


#define TRACE_SCN_ID_ANY ((UINTPTR)-1)

#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
#define TRACE_SCN_HWI_ACTIVE_IS(frame, value) ((UINT32)((frame).core.hwiActive) == (UINT32)(value))
#else
#define TRACE_SCN_HWI_ACTIVE_IS(frame, value) (TRUE)
#endif

#if defined(LOSCFG_CORTEX_M_NVIC) && defined(OS_SYS_VECTOR_CNT)
#define TRACE_SCN_HWI_VEC_BASE OS_SYS_VECTOR_CNT
#elif defined(LOSCFG_CORTEX_M_NVIC)
#define TRACE_SCN_HWI_VEC_BASE 16
#else
#define TRACE_SCN_HWI_VEC_BASE 0
#endif


#define TRACE_SCN_TASK_MODE_FLAG 0x40
#define TRACE_SCN_TID_MASK       0xFFFFu
#define TRACE_SCN_TID_OF(x)      ((UINT32)(x) & TRACE_SCN_TID_MASK)

STATIC INLINE BOOL TraceScnIdMatch(UINT32 type, UINTPTR frameId, UINTPTR id)
{
    if (id == TRACE_SCN_ID_ANY) {
        return TRUE;
    }
    if ((type & 0xFFFFFFF0) == TRACE_SCN_TASK_MODE_FLAG) {
        return TRACE_SCN_TID_OF(frameId) == TRACE_SCN_TID_OF(id);
    }
    return frameId == id;
}

STATIC INLINE TraceEventFrame *TraceScnFrames(OfflineHead *head, UINT32 *frameCount)
{
    if ((head == NULL) || (frameCount == NULL)) {
        return NULL;
    }
    *frameCount = (head->totalLen - head->frameOffset) / head->frameSize;
    return (TraceEventFrame *)((UINTPTR)head + head->frameOffset);
}

STATIC INLINE UINT32 TraceScnCount(const TraceEventFrame *frames, UINT32 frameCount,
                                   UINT32 type, UINTPTR id)
{
    UINT32 i;
    UINT32 hits = 0;

    if (frames == NULL) {
        return 0;
    }
    for (i = 0; i < frameCount; i++) {
        if (frames[i].eventType != type) {
            continue;
        }
        if (!TraceScnIdMatch(type, frames[i].identity, id)) {
            continue;
        }
        hits++;
    }
    return hits;
}

STATIC INLINE UINT32 TraceScnCountValid(const TraceEventFrame *frames, UINT32 frameCount)
{
    UINT32 i;
    UINT32 hits = 0;

    if (frames == NULL) {
        return 0;
    }
    for (i = 0; i < frameCount; i++) {
        if (frames[i].eventType != 0) {
            hits++;
        }
    }
    return hits;
}

STATIC INLINE INT32 TraceScnIndex(const TraceEventFrame *frames, UINT32 frameCount,
                                  UINT32 type, UINTPTR id, UINT32 k)
{
    UINT32 i;
    UINT32 hits = 0;

    if (frames == NULL) {
        return -1;
    }
    for (i = 0; i < frameCount; i++) {
        if (frames[i].eventType != type) {
            continue;
        }
        if (!TraceScnIdMatch(type, frames[i].identity, id)) {
            continue;
        }
        if (hits == k) {
            return (INT32)i;
        }
        hits++;
    }
    return -1;
}

#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
STATIC INLINE BOOL TraceScnBefore(const TraceEventFrame *a, const TraceEventFrame *b)
{
    return a->eventCount < b->eventCount;
}
#else
STATIC INLINE BOOL TraceScnBefore(const TraceEventFrame *a, const TraceEventFrame *b)
{
    return (UINTPTR)a < (UINTPTR)b;
}
#endif

STATIC INLINE INT32 TraceScnAfter(const TraceEventFrame *frames, UINT32 frameCount,
                                  const TraceEventFrame *start, UINT32 type, UINTPTR id)
{
    UINT32 i;

    if (frames == NULL) {
        return -1;
    }
    for (i = 0; i < frameCount; i++) {
        if ((frames[i].eventType != type) || TraceScnBefore(&frames[i], start)) {
            continue;
        }
        if (!TraceScnIdMatch(type, frames[i].identity, id)) {
            continue;
        }
        return (INT32)i;
    }
    return -1;
}

STATIC INLINE INT32 TraceScnPrior(const TraceEventFrame *frames, UINT32 frameCount,
                                  const TraceEventFrame *start, UINT32 type, UINTPTR id)
{
    UINT32 i;
    INT32 hit = -1;
    UINT32 maxCount = 0;

    if (frames == NULL) {
        return -1;
    }
    for (i = 0; i < frameCount; i++) {
        if ((frames[i].eventType != type) || !TraceScnBefore(&frames[i], start)) {
            continue;
        }
        if (!TraceScnIdMatch(type, frames[i].identity, id)) {
            continue;
        }
        if ((hit == -1) || (frames[i].eventCount >= maxCount)) {
            hit = (INT32)i;
            maxCount = frames[i].eventCount;
        }
    }
    return hit;
}


#define TRACE_SCN_AFFI(cpu) (0x1u << (cpu))

#if (LOSCFG_KERNEL_SMP == 1) && (LOSCFG_KERNEL_SMP_CORE_NUM > 1)
#define TRACE_SCN_SMP_DUALCORE 1
#else
#define TRACE_SCN_SMP_DUALCORE 0
#endif

#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
#define TRACE_SCN_CPU_IS(frame, value) ((UINT32)((frame).core.cpuId) == (UINT32)(value))
#else
#define TRACE_SCN_CPU_IS(frame, value) (TRUE)
#endif

STATIC INLINE UINT32 TraceScnCpuIdOf(const TraceEventFrame *frame)
{
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
    return (frame == NULL) ? 0 : (UINT32)frame->core.cpuId;
#else
    (VOID)frame;
    return 0;
#endif
}

STATIC INLINE UINT32 TraceScnCountCpu(const TraceEventFrame *frames, UINT32 frameCount, UINT32 cpu)
{
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
    UINT32 i;
    UINT32 hits = 0;

    if (frames == NULL) {
        return 0;
    }
    for (i = 0; i < frameCount; i++) {
        if ((frames[i].eventType != 0) && ((UINT32)frames[i].core.cpuId == cpu)) {
            hits++;
        }
    }
    return hits;
#else
    if ((cpu == 0) && (frames != NULL)) {
        return TraceScnCountValid(frames, frameCount);
    }
    return 0;
#endif
}

STATIC INLINE UINT32 TraceScnSortedIdx(const TraceEventFrame *frames, UINT32 frameCount,
                                       UINT32 *order, UINT32 orderCap)
{
    UINT32 i;
    UINT32 n = 0;

    if ((frames == NULL) || (order == NULL)) {
        return 0;
    }
    for (i = 0; i < frameCount; i++) {
        UINT32 j;
        if (frames[i].eventType == 0) {
            continue;
        }
        if (n >= orderCap) {
            break;
        }
        for (j = n; (j > 0) && TraceScnBefore(&frames[i], &frames[order[j - 1]]); j--) {
            order[j] = order[j - 1];
        }
        order[j] = (UINT32)i;
        n++;
    }
    return n;
}

#define TRACE_SCN_SEM_SLOT   3
#define TRACE_SCN_FLAG_SLOT  4
#define TRACE_SCN_REC_SLOT   2
#define TRACE_SCN_POOL_SIZE  0x1000

extern UINT32 g_traceSem[TRACE_SCN_SEM_SLOT];
extern UINT32 g_traceMux;
extern UINT32 g_traceQueue;
extern EVENT_CB_S g_traceEvent;
extern volatile UINT32 g_traceFlag[TRACE_SCN_FLAG_SLOT];
extern volatile UINT32 g_traceRec[TRACE_SCN_REC_SLOT];
extern UINT8 g_tracePool[TRACE_SCN_POOL_SIZE];

STATIC INLINE UINT32 TraceScnSessionBegin(UINT32 mask)
{
    LOS_TraceStop();
    LOS_TraceReset();
    LOS_TraceEventMaskSet(mask);
    return LOS_TraceStart();
}

STATIC INLINE VOID TraceScnSessionEnd(VOID)
{
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
}

STATIC INLINE TraceEventFrame *TraceScnCapture(OfflineHead **headOut, UINT32 *cntOut)
{
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;

    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    if (head != NULL) {
        frames = TraceScnFrames(head, cntOut);
    }
    if (headOut != NULL) {
        *headOut = head;
    }
    return frames;
}

STATIC INLINE UINT32 TraceScnTaskCreate(const CHAR *name, TSK_ENTRY_FUNC entry,
                                        UINT16 prio, UINT32 stackSize, UINT32 *tid)
{
    TSK_INIT_PARAM_S par = {0};

    par.pfnTaskEntry = entry;
    par.usTaskPrio = prio;
    par.pcName = (CHAR *)name;
    par.uwStackSize = stackSize;
    par.uwResved = LOS_TASK_STATUS_DETACHED;
    return LOS_TaskCreate(tid, &par);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* _IT_LOS_TRACE_SCN_H */
