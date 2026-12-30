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


static VOID Scn039HwiHandler(VOID *parm)
{
    (VOID)parm;
    TestHwiClear(HWI_NUM_TEST); /* the board TIMER1 level-irq: clear raw intr to avoid PLIC claim re-entry storm */
}

static VOID Scn039SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

/* Summary: SwtmrDelete(swtmrId); expects OK/2/TRUE/..., frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 vecId = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE;

    ret = TraceScnSessionBegin(TRACE_HWI_FLAG | TRACE_SWTMR_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SWTMR_CREATE(4, LOS_SWTMR_MODE_PERIOD, Scn039SwtmrHandler, &swtmrId, 0); /* 4: interval */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn039HwiHandler, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    TestHwiTrigger(HWI_NUM_TEST);
    LOS_TaskDelay(1);
    TestHwiTrigger(HWI_NUM_TEST);
    LOS_TaskDelay(2 * 4 + 2);

    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(4);
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, swtmrId, 0), -1, 0, EXIT);
    ret = (UINT32)TraceScnIndex(frames, frameCnt, SWTMR_START, swtmrId, 0);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    i = (UINT32)ret;
    ICUNIT_GOTO_EQUAL(frames[i].params[0], LOS_SWTMR_MODE_PERIOD, frames[i].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[i].params[1], 4, frames[i].params[1], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_STOP, swtmrId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_DELETE, swtmrId, 0), -1, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_EXPIRED, swtmrId), 2, 2, EXIT);
    {
        INT32 idxStop = TraceScnIndex(frames, frameCnt, SWTMR_STOP, swtmrId, 0);
        for (i = 0; i < frameCnt; i++) {
            if ((frames[i].eventType == SWTMR_EXPIRED) && (frames[i].identity == swtmrId) &&
                (TraceScnBefore(&frames[idxStop], &frames[i]) == TRUE)) {
                ICUNIT_GOTO_EQUAL(0, 1, i, EXIT);
            }
        }
    }

    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, HWI_CREATE, HWI_NUM_TEST, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, HWI_CREATE_SHARE, HWI_NUM_TEST, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, HWI_ENABLE, HWI_NUM_TEST, 0), -1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST), 2, 2, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == HWI_TRIGGER) && (frames[i].identity == HWI_NUM_TEST)) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[i], 0), TRUE, 0, EXIT);
        }
    }

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, vecId), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, vecId), 2, 2, EXIT);
    {
        INT32 idxIn = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecId, 0);
        INT32 idxOut = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecId, 0);
        ICUNIT_GOTO_NOT_EQUAL(idxIn, -1, idxIn, EXIT);
        ICUNIT_GOTO_NOT_EQUAL(idxOut, -1, idxOut, EXIT);
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxIn], &frames[idxOut]), TRUE, 0, EXIT);
    }

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, TRACE_SCN_TICK_VEC), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, TRACE_SCN_TICK_VEC), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_TRIGGER, TRACE_SCN_TICK_VEC), 0, 0, EXIT);

EXIT:
    (VOID)LOS_SwtmrDelete(swtmrId);
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace039(VOID)
{
    TEST_ADD_CASE("ItLosTrace039", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
