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


static VOID Scn015SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

/* Summary: LOS_TraceRecordGet and LOS_TraceStop right after a reset (no frames yet); expects OK. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 queueId = (UINT32)-1;
    UINT32 semId = (UINT32)-1;
    UINT32 muxId = (UINT32)-1;
    UINT32 swtmrId = (UINT32)-1;
    static EVENT_CB_S eventCb;
    UINT32 readBuf = 0;
    UINT32 readSize;
    INT32 idx;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    (VOID)memset_s(&eventCb, sizeof(EVENT_CB_S), 0, sizeof(EVENT_CB_S));

    ret = TraceScnSessionBegin(TRACE_QUE_FLAG | TRACE_EVENT_FLAG | TRACE_SEM_FLAG | TRACE_MUX_FLAG | TRACE_SWTMR_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 0, 0, EXIT);

    ret = LOS_QueueCreate("scn015q", 2, &queueId, 0, 8);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(1, &semId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxCreate(&muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventInit(&eventCb);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SWTMR_CREATE(1000, LOS_SWTMR_MODE_PERIOD, Scn015SwtmrHandler, &swtmrId, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_QueueWriteCopy(queueId, &readBuf, sizeof(UINT32), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    readSize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(queueId, &readBuf, &readSize, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(semId, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPost(semId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxPend(muxId, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxPost(muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventWrite(&eventCb, 0x1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventRead(&eventCb, 0x1, LOS_WAITMODE_OR, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, 0x1, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventDestroy(&eventCb);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete(muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(semId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 20, TraceScnCountValid(frames, frameCnt), EXIT);

    idx = TraceScnIndex(frames, frameCnt, QUEUE_CREATE, queueId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], 2, frames[idx].params[0], EXIT);        /* len */
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 8, frames[idx].params[1], EXIT);        /* msgSize */
    idx = TraceScnIndex(frames, frameCnt, SEM_CREATE, semId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 1, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_CREATE, muxId, 0), -1, 0, EXIT);
    idx = TraceScnIndex(frames, frameCnt, EVENT_CREATE, (UINTPTR)&eventCb, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, swtmrId, 0), -1, 0, EXIT);

    idx = TraceScnIndex(frames, frameCnt, QUEUE_RW, queueId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], OS_QUEUE_WRITE_TAIL, frames[idx].params[2], EXIT);
    idx = TraceScnIndex(frames, frameCnt, QUEUE_RW, queueId, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], OS_QUEUE_READ_HEAD, frames[idx].params[2], EXIT);
    idx = TraceScnIndex(frames, frameCnt, SEM_PEND, semId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], 1, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], LOS_NO_WAIT, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SEM_POST, semId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_PEND, muxId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_POST, muxId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, EVENT_WRITE, (UINTPTR)&eventCb, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, EVENT_READ, (UINTPTR)&eventCb, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_START, swtmrId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_STOP, swtmrId, 0), -1, 0, EXIT);

    idx = TraceScnIndex(frames, frameCnt, SEM_DELETE, semId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, EVENT_DELETE, (UINTPTR)&eventCb, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, QUEUE_DELETE, queueId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_USED, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MUX_DELETE, muxId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 0, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_DELETE, swtmrId, 0),
                          -1, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, queueId),
                      TraceScnCount(frames, frameCnt, QUEUE_DELETE, queueId), 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, semId),
                      TraceScnCount(frames, frameCnt, SEM_DELETE, semId), 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_CREATE, muxId),
                      TraceScnCount(frames, frameCnt, MUX_DELETE, muxId), 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CREATE, (UINTPTR)&eventCb),
                      TraceScnCount(frames, frameCnt, EVENT_DELETE, (UINTPTR)&eventCb), 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_CREATE, swtmrId),
                      TraceScnCount(frames, frameCnt, SWTMR_DELETE, swtmrId),
                      0, EXIT);

EXIT:
    (VOID)LOS_SwtmrDelete(swtmrId);
    (VOID)LOS_EventDestroy(&eventCb);
    (VOID)LOS_MuxDelete(muxId);
    (VOID)LOS_SemDelete(semId);
    (VOID)LOS_QueueDelete(queueId);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace015(VOID)
{
    TEST_ADD_CASE("ItLosTrace015", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
