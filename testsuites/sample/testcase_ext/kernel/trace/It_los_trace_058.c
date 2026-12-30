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


static UINT32 Scn058TaskA(UINT32 arg)
{
    (VOID)arg;
    LOS_TRACE_EASY(0x5, 0x55);
    g_traceFlag[0] = 1;
    return 0;
}

static VOID Scn058HwiHandler(VOID *parm)
{
    (VOID)parm;
    g_traceRec[0] = LOS_CurTaskIDGet();
    LOS_TRACE_EASY(0x6, 0x66);
    g_traceFlag[1] = 1;
    TestHwiClear(HWI_NUM_TEST); /* the board TIMER1 level-irq: clear raw intr to avoid PLIC claim re-entry storm */
}

static VOID Scn058SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
    g_traceRec[1] = LOS_CurTaskIDGet();
    LOS_TRACE_EASY(0x7, 0x77);
    g_traceFlag[2] = 1;
}

/* Summary: HwiEnable (from a helper task)(HWI_NUM_TEST); expects OK/taTid/TRUE, g_traceFlag[1]=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 taTid = (UINT32)-1;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxTa, idxIsr, idxTmr;

    testTid = LOS_CurTaskIDGet();
    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;
    g_traceFlag[2] = 0;

    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn058A", (TSK_ENTRY_FUNC)Scn058TaskA, (TASK_PRIO_TEST - 5),
                             (TASK_STACK_SIZE_TEST), &taTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (i = 0; (g_traceFlag[0] == 0) && (i < 100000); i++) {
    }

    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn058HwiHandler, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestHwiTrigger(HWI_NUM_TEST);
    for (i = 0; (g_traceFlag[1] == 0) && (i < 100000); i++) {
    }
    ICUNIT_GOTO_EQUAL(g_traceFlag[1], 1, g_traceFlag[1], EXIT);

    ret = LOS_SWTMR_CREATE(2, LOS_SWTMR_MODE_ONCE, Scn058SwtmrHandler, &swtmrId, 0); /* 2: interval */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(4);
    ICUNIT_GOTO_EQUAL(g_traceFlag[2], 1, g_traceFlag[2], EXIT);
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxTa = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x5, 0x55, 0);
    idxIsr = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x6, 0x66, 0);
    idxTmr = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0x77, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxTa, -1, idxTa, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxIsr, -1, idxIsr, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxTmr, -1, idxTmr, EXIT);

    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxTa].curTask), taTid, TRACE_SCN_TID_OF(frames[idxTa].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTa], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxIsr].curTask),
                      g_traceRec[0],
                      TRACE_SCN_TID_OF(frames[idxIsr].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(g_traceRec[0], testTid, g_traceRec[0], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxIsr], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxTmr].curTask),
                      g_traceRec[1],
                      TRACE_SCN_TID_OF(frames[idxTmr].curTask),
                      EXIT);
#if defined(LOSCFG_BASE_CORE_SWTMR_IN_ISR)
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTmr], 1), TRUE, 0, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTmr], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(g_traceRec[1], testTid, g_traceRec[1], EXIT);
#endif
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxTa].curTask),
                          TRACE_SCN_TID_OF(frames[idxIsr].curTask),
                          TRACE_SCN_TID_OF(frames[idxTa].curTask),
                          EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxTa].curTask),
                          TRACE_SCN_TID_OF(frames[idxTmr].curTask),
                          TRACE_SCN_TID_OF(frames[idxTa].curTask),
                          EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxIsr].curTask),
                          TRACE_SCN_TID_OF(frames[idxTmr].curTask),
                          TRACE_SCN_TID_OF(frames[idxIsr].curTask),
                          EXIT);

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    (VOID)LOS_SwtmrDelete(swtmrId);
    (VOID)LOS_TaskDelete(taTid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace058(VOID)
{
    TEST_ADD_CASE("ItLosTrace058", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
