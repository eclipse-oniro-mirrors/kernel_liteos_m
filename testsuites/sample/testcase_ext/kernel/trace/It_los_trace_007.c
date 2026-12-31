/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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


static UINT32 Scn007TaskH(UINT32 arg)
{
    (VOID)arg;
    LOS_TaskDelay(5);
    g_traceFlag[0] = 1;
    LOS_TaskDelay(100);
    return 0;
}

static UINT32 Scn007TaskL(UINT32 arg)
{
    UINT64 startTick;
    (VOID)arg;
    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] == 0) && ((LOS_TickCountGet() - startTick) < 8)) {
    }
    if (g_traceFlag[0] == 0) {
        g_traceFlag[1] = 1;
    }
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: OsTraceIsEnable; expects OK/TRUE/&frames[iSwPreempt]), frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 hTid = (UINT32)-1;
    UINT32 lTid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 iCreateH, iCreateL, iSwPreempt;
    const TraceEventFrame *anchor = NULL;

    testTid = LOS_CurTaskIDGet();
    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(OsTraceIsEnable(), TRUE, 0, EXIT);

    ret = TraceScnTaskCreate("scn007H", (TSK_ENTRY_FUNC)Scn007TaskH, (TASK_PRIO_TEST - 2),
                             (LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE), &hTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn007L", (TSK_ENTRY_FUNC)Scn007TaskL, (TASK_PRIO_TEST - 1),
                             (LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE), &lTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    iCreateH = TraceScnIndex(frames, frameCnt, TASK_CREATE, hTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateH].params[0], OS_TASK_STATUS_SUSPEND, frames[iCreateH].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateH].params[1], TASK_PRIO_TEST - 2, frames[iCreateH].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      EXIT);

    anchor = &frames[iCreateH];
    iCreateH = TraceScnAfter(frames, frameCnt, anchor, TASK_RESUME, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[0], TASK_PRIO_TEST, frames[iSwPreempt].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[1], OS_TASK_STATUS_READY, frames[iSwPreempt].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[2], TASK_PRIO_TEST - 2, frames[iSwPreempt].params[2], EXIT);

    anchor = &frames[iSwPreempt];
    iCreateH = TraceScnAfter(frames, frameCnt, anchor, TASK_DELAY, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateH].params[0], 5, frames[iCreateH].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      hTid,
                      TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      EXIT);

    iCreateL = TraceScnIndex(frames, frameCnt, TASK_CREATE, lTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(iCreateL, -1, iCreateL, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateL].params[0], OS_TASK_STATUS_SUSPEND, frames[iCreateL].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateL].params[1], TASK_PRIO_TEST - 1, frames[iCreateL].params[1], EXIT);

    anchor = &frames[iCreateL];
    ICUNIT_GOTO_NOT_EQUAL((INT32)TraceScnAfter(frames, frameCnt, anchor, TASK_RESUME, lTid), -1, 0, EXIT);
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, lTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[0], TASK_PRIO_TEST, frames[iSwPreempt].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[2], TASK_PRIO_TEST - 1, frames[iSwPreempt].params[2], EXIT);

    iCreateH = TraceScnIndex(frames, frameCnt, TASK_RESUME, hTid, 1);
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      lTid,
                      TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[iCreateH], 1), TRUE, 0, EXIT);

    anchor = &frames[iCreateH];
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[2], TASK_PRIO_TEST - 2, frames[iSwPreempt].params[2], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(frames[iSwPreempt].params[0], frames[iSwPreempt].params[2],
                          frames[iSwPreempt].params[0], EXIT);
    if (TRACE_SCN_TID_OF(frames[iSwPreempt].curTask) == lTid) {
        ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[0], TASK_PRIO_TEST - 1, frames[iSwPreempt].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[1], OS_TASK_STATUS_READY, frames[iSwPreempt].params[1], EXIT);
    } else {
        UINT32 piercerTid;
        INT32 iRes;
        piercerTid = TRACE_SCN_TID_OF(frames[iSwPreempt].curTask);
        ICUNIT_GOTO_EQUAL((frames[iSwPreempt].params[0] < (UINTPTR)(TASK_PRIO_TEST - 1)), TRUE,
                          (UINT32)frames[iSwPreempt].params[0], EXIT);
        iRes = TraceScnAfter(frames, frameCnt, anchor, TASK_RESUME, piercerTid);
        ICUNIT_GOTO_NOT_EQUAL(iRes, -1, iRes, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[iRes], 1), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[iRes], &frames[iSwPreempt]), TRUE, 0, EXIT);
    }

    anchor = &frames[iSwPreempt];
    iCreateH = TraceScnAfter(frames, frameCnt, anchor, TASK_DELAY, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateH].params[0], 100, frames[iCreateH].params[0], EXIT);

    anchor = &frames[iCreateH];
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, lTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      hTid,
                      TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[1], OS_TASK_STATUS_DELAY, frames[iSwPreempt].params[1], EXIT);

    anchor = &frames[iSwPreempt];
    iCreateL = TraceScnAfter(frames, frameCnt, anchor, TASK_DELAY, lTid);
    ICUNIT_GOTO_NOT_EQUAL(iCreateL, -1, iCreateL, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateL].params[0], 100, frames[iCreateL].params[0], EXIT);

    anchor = &frames[iCreateL];
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, testTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      lTid,
                      TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[1], OS_TASK_STATUS_DELAY, frames[iSwPreempt].params[1], EXIT);

    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[1], 0, g_traceFlag[1], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(hTid);
    (VOID)LOS_TaskDelete(lTid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace007(VOID)
{
    TEST_ADD_CASE("ItLosTrace007", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
