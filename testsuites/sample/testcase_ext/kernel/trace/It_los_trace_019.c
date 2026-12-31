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


static UINT32 Scn019SemHelper(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[2], 100);
    (VOID)LOS_SemPost(g_traceSem[1]);
    LOS_TaskDelay(200);
    return 0;
}

static UINT32 Scn019MuxHelper(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_MuxPend(g_traceMux, LOS_WAIT_FOREVER);
    (VOID)LOS_SemPend(g_traceSem[0], 100);
    (VOID)LOS_MuxPost(g_traceMux);
    (VOID)LOS_SemPost(g_traceSem[1]);
    LOS_TaskDelay(200);
    return 0;
}

static UINT32 Scn019EventHelper(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_EventRead(&g_traceEvent, 0x1, LOS_WAITMODE_OR, 100);
    (VOID)LOS_SemPost(g_traceSem[1]);
    LOS_TaskDelay(200);
    return 0;
}

static UINT32 Scn019SpawnHelper(TSK_ENTRY_FUNC entry, const CHAR *name)
{
    UINT32 tid = (UINT32)-1;

    if (TraceScnTaskCreate(name, entry, (TASK_PRIO_TEST + 1),
                           (TASK_STACK_SIZE_TEST), &tid) != LOS_OK) {
        return (UINT32)-1;
    }
    return tid;
}

/* Summary: TraceStop/TraceRecordGet; expects OK/SEM_PENDED/EVENT_SHOULD_NOT_D/..., tidA!=(UINT32)-1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 tidA = (UINT32)-1;
    UINT32 tidB = (UINT32)-1;
    UINT32 tidC = (UINT32)-1;
    INT32 idx;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    (VOID)memset_s(&g_traceEvent, sizeof(EVENT_CB_S), 0, sizeof(EVENT_CB_S));

    ret = LOS_SemCreate(0, &g_traceSem[1]);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = TraceScnSessionBegin(TRACE_SEM_FLAG | TRACE_MUX_FLAG | TRACE_EVENT_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SemCreate(0, &g_traceSem[2]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    tidA = Scn019SpawnHelper((TSK_ENTRY_FUNC)Scn019SemHelper, "scn019s");
    ICUNIT_GOTO_NOT_EQUAL(tidA, (UINT32)-1, tidA, EXIT);
    LOS_TaskDelay(1);
    ret = LOS_SemDelete(g_traceSem[2]);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_SEM_PENDED, ret, EXIT);
    ret = LOS_SemPost(g_traceSem[2]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_traceSem[1], 50);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(g_traceSem[2]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MuxCreate(&g_traceMux);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    tidB = Scn019SpawnHelper((TSK_ENTRY_FUNC)Scn019MuxHelper, "scn019m");
    ICUNIT_GOTO_NOT_EQUAL(tidB, (UINT32)-1, tidB, EXIT);
    LOS_TaskDelay(1);
    ret = LOS_MuxDelete(g_traceMux);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPost(g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_traceSem[1], 50);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete(g_traceMux);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_EventInit(&g_traceEvent);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    tidC = Scn019SpawnHelper((TSK_ENTRY_FUNC)Scn019EventHelper, "scn019e");
    ICUNIT_GOTO_NOT_EQUAL(tidC, (UINT32)-1, tidC, EXIT);
    LOS_TaskDelay(1);
    ret = LOS_EventDestroy(&g_traceEvent);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_EVENT_SHOULD_NOT_DESTROYED, ret, EXIT);
    ret = LOS_EventWrite(&g_traceEvent, 0x1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_traceSem[1], 50);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventInit(NULL);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventDestroy(NULL);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventDestroy(&g_traceEvent);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, g_traceSem[2]), 1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_CREATE, g_traceMux), 1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CREATE, (UINTPTR)&g_traceEvent), 1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CREATE, (UINTPTR)NULL), 1, 0, EXIT);

    idx = TraceScnIndex(frames, frameCnt, SEM_DELETE, g_traceSem[2], 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_ERRNO_SEM_PENDED, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, SEM_DELETE, g_traceSem[2], 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);

    idx = TraceScnIndex(frames, frameCnt, MUX_DELETE, g_traceMux, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(frames[idx].params[1], 0, frames[idx].params[1], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MUX_DELETE, g_traceMux, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 0, frames[idx].params[1], EXIT);

    idx = TraceScnIndex(frames, frameCnt, EVENT_DELETE, (UINTPTR)&g_traceEvent, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_ERRNO_EVENT_SHOULD_NOT_DESTROYED, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, EVENT_DELETE, (UINTPTR)&g_traceEvent, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_DELETE, (UINTPTR)NULL), 0, 0, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == SEM_DELETE) && (frames[i].identity == g_traceSem[2]) &&
            (frames[i].params[0] == LOS_OK)) {
            break;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(i, frameCnt, i, EXIT);

    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SEM_PEND, g_traceSem[2], 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SEM_POST, g_traceSem[2], 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_PEND, g_traceMux, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_POST, g_traceMux, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, EVENT_READ, (UINTPTR)&g_traceEvent, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, EVENT_WRITE, (UINTPTR)&g_traceEvent, 0), -1, 0, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(tidA);
    (VOID)LOS_TaskDelete(tidB);
    (VOID)LOS_TaskDelete(tidC);
    (VOID)LOS_SemDelete(g_traceSem[2]);
    (VOID)LOS_MuxDelete(g_traceMux);
    (VOID)LOS_EventDestroy(&g_traceEvent);
    (VOID)LOS_SemDelete(g_traceSem[1]);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace019(VOID)
{
    TEST_ADD_CASE("ItLosTrace019", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
