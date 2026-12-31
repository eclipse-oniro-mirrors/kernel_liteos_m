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


static VOID Scn017SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

/* Summary: TraceStop/TraceRecordGet; expects OK/1/3/..., head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 t1Tid = (UINT32)-1;
    UINT32 t2Tid = (UINT32)-1;
    UINT32 t3Tid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    ret = TraceScnSessionBegin(TRACE_SWTMR_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SWTMR_CREATE(1000, LOS_SWTMR_MODE_PERIOD, Scn017SwtmrHandler, &t2Tid, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(t2Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStop(t2Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrDelete(t2Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SWTMR_CREATE(2, LOS_SWTMR_MODE_NO_SELFDELETE, Scn017SwtmrHandler, &t3Tid, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(t3Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(3);
    ret = LOS_SwtmrDelete(t3Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SWTMR_CREATE(2, LOS_SWTMR_MODE_ONCE, Scn017SwtmrHandler, &t1Tid, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(t1Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(3);
    ret = LOS_SwtmrDelete(t1Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, t2Tid, 0), -1, 0, EXIT);
    idx = TraceScnIndex(frames, frameCnt, SWTMR_START, t2Tid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_SWTMR_MODE_PERIOD, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 1000, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_STOP, t2Tid, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_DELETE, t2Tid, 0),
                          -1, 0, EXIT);

    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, t3Tid, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_START, t3Tid, 0), -1, 0, EXIT);
    ret = TraceScnCount(frames, frameCnt, SWTMR_EXPIRED, t3Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_DELETE, t3Tid, 0),
                          -1, 0, EXIT);

    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, t1Tid, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_START, t1Tid, 0), -1, 0, EXIT);
    ret = TraceScnCount(frames, frameCnt, SWTMR_EXPIRED, t1Tid);
    ICUNIT_GOTO_EQUAL(ret, 1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, t1Tid), 0, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_CREATE, TRACE_SCN_ID_ANY), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);

EXIT:
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace017(VOID)
{
    TEST_ADD_CASE("ItLosTrace017", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
