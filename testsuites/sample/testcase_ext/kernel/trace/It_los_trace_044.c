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


static VOID Scn044SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

/* Summary: TraceStop/TraceRecordGet; expects OK/3/TRUE/..., head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxCreate, idxStart, idxStop;
    INT32 idxExp[3];

    ret = TraceScnSessionBegin(TRACE_HWI_FLAG | TRACE_SWTMR_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SWTMR_CREATE(3, LOS_SWTMR_MODE_PERIOD, Scn044SwtmrHandler, &swtmrId, 0); /* 3: interval */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TaskDelay(3 * 3 + 1);

    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(3);
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxCreate = TraceScnIndex(frames, frameCnt, SWTMR_CREATE, swtmrId, 0);
    idxStart = TraceScnIndex(frames, frameCnt, SWTMR_START, swtmrId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxCreate, -1, idxCreate, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxStart, -1, idxStart, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxStart].params[0], LOS_SWTMR_MODE_PERIOD, frames[idxStart].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxStart].params[1], 3, frames[idxStart].params[1], EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_EXPIRED, swtmrId), 3, 3, EXIT);
    for (i = 0; i < 3; i++) {
        idxExp[i] = TraceScnIndex(frames, frameCnt, SWTMR_EXPIRED, swtmrId, i);
        ICUNIT_GOTO_NOT_EQUAL(idxExp[i], -1, idxExp[i], EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxExp[i]], 1), TRUE, 0, EXIT);
        if (i > 0) {
            ICUNIT_GOTO_EQUAL(frames[idxExp[i - 1]].curTime < frames[idxExp[i]].curTime, TRUE, i, EXIT);
        }
    }

    idxStop = TraceScnIndex(frames, frameCnt, SWTMR_STOP, swtmrId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxStop, -1, idxStop, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == SWTMR_EXPIRED) && (frames[i].identity == swtmrId) &&
            (TraceScnBefore(&frames[idxStop], &frames[i]) == TRUE)) {
            ICUNIT_GOTO_EQUAL(0, 1, i, EXIT);
        }
    }
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxCreate], &frames[idxStart]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxStart], &frames[idxExp[0]]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxExp[2]], &frames[idxStop]), TRUE, 0, EXIT);

EXIT:
    (VOID)LOS_SwtmrDelete(swtmrId);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace044(VOID)
{
    TEST_ADD_CASE("ItLosTrace044", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
