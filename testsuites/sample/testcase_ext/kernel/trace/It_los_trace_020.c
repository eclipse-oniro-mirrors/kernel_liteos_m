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


static VOID Scn020SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

static UINT32 Scn020TaskT1(UINT32 arg)
{
    (VOID)arg;
    LOS_TaskDelay(1000);
    return 0;
}

/* Summary: TraceStop/TraceRecordGet; expects OK/1/frameCnt/..., head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 t1Tid = (UINT32)-1;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 semId = (UINT32)-1;
    UINT32 muxId = (UINT32)-1;
    UINT32 queueId = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG | TRACE_SWTMR_FLAG | TRACE_SEM_FLAG | TRACE_MUX_FLAG | TRACE_QUE_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn020T1", (TSK_ENTRY_FUNC)Scn020TaskT1, (TASK_PRIO_TEST + 1),
                             (TASK_STACK_SIZE_TEST), &t1Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SWTMR_CREATE(1000, LOS_SWTMR_MODE_PERIOD, Scn020SwtmrHandler, &swtmrId, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &semId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxCreate(&muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn020q", 2, &queueId, 0, 4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_TaskDelete(g_taskMaxNum);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrDelete(0xFFFFFFFF);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete((UINT32)LOSCFG_BASE_IPC_SEM_LIMIT);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete((UINT32)LOSCFG_BASE_IPC_MUX_LIMIT);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete((UINT32)LOSCFG_BASE_IPC_QUEUE_LIMIT);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_TaskDelete(t1Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(semId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete(muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_TaskDelete(t1Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(semId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete(muxId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_CREATE, t1Tid), 1, t1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_DELETE, t1Tid), 1, t1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_DELETE, TRACE_SCN_ID_ANY), 1, 1, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, swtmrId), 1,
                      swtmrId, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_DELETE, semId), 2, semId, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, TRACE_SCN_ID_ANY), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, swtmrId), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_DELETE, semId), 2, semId, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_DELETE, muxId), 2, muxId, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_DELETE, queueId), 2, queueId, EXIT);

    idx = TraceScnIndex(frames, frameCnt, SEM_DELETE, semId, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MUX_DELETE, muxId, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_UNUSED, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, QUEUE_DELETE, queueId, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_UNUSED, frames[idx].params[0], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(t1Tid);
    (VOID)LOS_SwtmrDelete(swtmrId);
    (VOID)LOS_SemDelete(semId);
    (VOID)LOS_MuxDelete(muxId);
    (VOID)LOS_QueueDelete(queueId);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace020(VOID)
{
    TEST_ADD_CASE("ItLosTrace020", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
