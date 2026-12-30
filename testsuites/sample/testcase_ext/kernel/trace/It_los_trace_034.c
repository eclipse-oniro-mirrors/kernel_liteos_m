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

#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"


static UINT32 Scn034Consumer(UINT32 arg)
{
    UINT32 ret;
    (VOID)arg;
    ret = LOS_EventRead(&g_traceEvent, 0x1, LOS_WAITMODE_OR, LOS_WAIT_FOREVER);
    if (ret != 0x1) {
        return LOS_NOK;
    }
    g_traceFlag[0] = 1;
    ret = LOS_EventRead(&g_traceEvent, 0x2, LOS_WAITMODE_OR, LOS_WAIT_FOREVER);
    if (ret != 0x2) {
        return LOS_NOK;
    }
    g_traceFlag[0] = 2;
    return LOS_SemPost(g_traceSem[0]);
}

/* Summary: TraceStop/TraceRecordGet; expects OK/frameCnt/&frames[idxW1])/..., g_traceFlag[0]=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 consTid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxR1, idxW1, idxR2, idxW2;
    UINT32 roundCnt = 0;

    (VOID)memset_s(&g_traceEvent, sizeof(EVENT_CB_S), 0, sizeof(EVENT_CB_S));
    g_traceFlag[0] = 0;

    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = TraceScnSessionBegin(TRACE_EVENT_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_EventInit(&g_traceEvent);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = TraceScnTaskCreate("scn034C", (TSK_ENTRY_FUNC)Scn034Consumer, (TASK_PRIO_TEST - 5),
                             (TASK_STACK_SIZE_TEST), &consTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_EventWrite(&g_traceEvent, 0x1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    while ((g_traceFlag[0] < 1) && (roundCnt < 100000)) {
        roundCnt++;
    }
    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    ret = LOS_EventWrite(&g_traceEvent, 0x2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_traceSem[0], 50);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 2, g_traceFlag[0], EXIT);

    ret = LOS_EventClear(&g_traceEvent, 0xFFFFFFFF);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CREATE, (UINTPTR)&g_traceEvent), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_READ, (UINTPTR)&g_traceEvent), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_WRITE, (UINTPTR)&g_traceEvent), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CLEAR, (UINTPTR)&g_traceEvent), 1, 1, EXIT);

    idxR1 = TraceScnIndex(frames, frameCnt, EVENT_READ, (UINTPTR)&g_traceEvent, 0);
    idxW1 = TraceScnIndex(frames, frameCnt, EVENT_WRITE, (UINTPTR)&g_traceEvent, 0);
    idxR2 = TraceScnIndex(frames, frameCnt, EVENT_READ, (UINTPTR)&g_traceEvent, 1);
    idxW2 = TraceScnIndex(frames, frameCnt, EVENT_WRITE, (UINTPTR)&g_traceEvent, 1);
    ICUNIT_GOTO_NOT_EQUAL(idxR1, -1, idxR1, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxW1, -1, idxW1, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxR2, -1, idxR2, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxW2, -1, idxW2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxR1], &frames[idxW1]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxW1], &frames[idxR2]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxR2], &frames[idxW2]), TRUE, 0, EXIT);

    ICUNIT_GOTO_EQUAL(frames[idxW1].params[1], 0x1, frames[idxW1].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxW2].params[1], 0x2, frames[idxW2].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxR1].params[1], 0x1, frames[idxR1].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxR2].params[1], 0x2, frames[idxR2].params[1], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(consTid);
    (VOID)LOS_EventDestroy(&g_traceEvent);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace034(VOID)
{
    TEST_ADD_CASE("ItLosTrace034", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
