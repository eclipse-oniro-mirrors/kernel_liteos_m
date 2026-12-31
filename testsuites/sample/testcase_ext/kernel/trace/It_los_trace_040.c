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


static VOID Scn040HwiHandler(VOID *parm)
{
    (VOID)parm;
    TestHwiClear(HWI_NUM_TEST); /* the board TIMER1 level-irq: clear raw intr to avoid PLIC claim re-entry storm */
}

/* Summary: TraceStop/TraceRecordGet; expects OK/1/trigTimes/..., head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 k;
    const UINT32 trigTimes = 8;
    UINT32 vecId = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    ret = TraceScnSessionBegin(TRACE_HWI_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn040HwiHandler, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    for (k = 0; k < trigTimes; k++) {
        TestHwiTrigger(HWI_NUM_TEST);
        LOS_TaskDelay(1);
    }
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_CREATE, HWI_NUM_TEST), 1, 1, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnCount(frames, frameCnt, HWI_ENABLE, HWI_NUM_TEST), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST), trigTimes, trigTimes, EXIT);
    for (k = 0; k < frameCnt; k++) {
        if ((frames[k].eventType == HWI_TRIGGER) && (frames[k].identity == HWI_NUM_TEST)) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[k], 0), TRUE, 0, EXIT);
        }
    }

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, vecId), trigTimes, trigTimes, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, vecId), trigTimes, trigTimes, EXIT);

    for (k = 0; k < trigTimes; k++) {
        INT32 idxIn = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecId, k);
        INT32 idxOut = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecId, k);
        ICUNIT_GOTO_NOT_EQUAL(idxIn, -1, idxIn, EXIT);
        ICUNIT_GOTO_NOT_EQUAL(idxOut, -1, idxOut, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxIn].curTask),
                          LOS_CurTaskIDGet(),
                          TRACE_SCN_TID_OF(frames[idxIn].curTask),
                          EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxOut].curTask),
                          LOS_CurTaskIDGet(),
                          TRACE_SCN_TID_OF(frames[idxOut].curTask),
                          EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxIn], 1), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxOut], 1), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxIn], &frames[idxOut]), TRUE, k, EXIT);
        if (k > 0) {
            INT32 idxPrevOut = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecId, k - 1);
            ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPrevOut], &frames[idxIn]), TRUE, k, EXIT);
        }
    }

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace040(VOID)
{
    TEST_ADD_CASE("ItLosTrace040", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
