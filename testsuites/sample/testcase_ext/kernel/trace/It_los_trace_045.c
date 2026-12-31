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


static VOID Scn045HwiHandler(VOID *parm)
{
    (VOID)parm;
    TestHwiClear(HWI_NUM_TEST); /* the board TIMER1 level-irq: clear raw intr to avoid PLIC claim re-entry storm */
}

static VOID Scn045SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
    g_traceRec[0] = LOS_CurTaskIDGet();
    LOS_TRACE_EASY(0x3, 0x333);
    g_traceFlag[0] = 1;
}

/* Summary: TRACE_EASY (from a helper task)(0xE); expects OK/&frames[idxIn])/&frames[idxOut])/..., g_traceFlag[0]=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 i;
    UINT32 vecId = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxTrig, idxIn, idxOut, idxEasyE;
    INT32 idxExpired, idxCbEasy;

    testTid = LOS_CurTaskIDGet();
    g_traceRec[0] = 0;
    g_traceFlag[0] = 0;

    ret = TraceScnSessionBegin(TRACE_HWI_FLAG | TRACE_TASK_FLAG | TRACE_SWTMR_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn045HwiHandler, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestHwiTrigger(HWI_NUM_TEST);
    LOS_TRACE_EASY(0xE, 0xEEE);

    ret = LOS_SWTMR_CREATE(1, LOS_SWTMR_MODE_ONCE, Scn045SwtmrHandler, &swtmrId, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(2);
    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxTrig = TraceScnIndex(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST, 0);
    idxIn = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecId, 0);
    idxOut = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecId, 0);
    idxEasyE = TraceScnIndex(frames, frameCnt, 0xFFFFFFF0 | 0xE, TRACE_SCN_ID_ANY, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxTrig, -1, idxTrig, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxIn, -1, idxIn, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxOut, -1, idxOut, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxEasyE, -1, idxEasyE, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxTrig], &frames[idxIn]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxIn], &frames[idxOut]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxOut], &frames[idxEasyE]), TRUE, 0, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == TASK_SWITCH) &&
            TraceScnBefore(&frames[idxIn], &frames[i]) &&
            TraceScnBefore(&frames[i], &frames[idxOut])) {
            ICUNIT_GOTO_EQUAL(0, 1, i, EXIT);
        }
    }
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxIn], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxOut], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxIn].curTask), testTid, TRACE_SCN_TID_OF(frames[idxIn].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxOut].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[idxOut].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxEasyE], 0), TRUE, 0, EXIT);

    idxExpired = TraceScnIndex(frames, frameCnt, SWTMR_EXPIRED, swtmrId, 0);
    idxCbEasy = TraceScnIndex(frames, frameCnt, 0xFFFFFFF0 | 0x3, TRACE_SCN_ID_ANY, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxExpired, -1, idxExpired, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxCbEasy, -1, idxCbEasy, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxExpired], &frames[idxCbEasy]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxExpired], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxCbEasy].curTask),
                      g_traceRec[0],
                      TRACE_SCN_TID_OF(frames[idxCbEasy].curTask),
                      EXIT);
#if defined(LOSCFG_BASE_CORE_SWTMR_IN_ISR)
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxCbEasy], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxExpired].curTask),
                      g_traceRec[0],
                      TRACE_SCN_TID_OF(frames[idxExpired].curTask),
                      EXIT);
#else
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxCbEasy], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxExpired].curTask),
                          g_traceRec[0],
                          TRACE_SCN_TID_OF(frames[idxExpired].curTask),
                          EXIT);
#endif

    {
        UINT32 found = 0;
        for (i = 0; i < frameCnt; i++) {
            if ((frames[i].eventType == TASK_SWITCH) && (frames[i].params[0] != frames[i].params[2])) {
                found = 1;
                break;
            }
        }
        ICUNIT_GOTO_EQUAL(found, 1, found, EXIT);
    }

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    (VOID)LOS_SwtmrDelete(swtmrId);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace045(VOID)
{
    TEST_ADD_CASE("ItLosTrace045", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
