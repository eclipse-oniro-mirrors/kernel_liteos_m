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


static UINT32 Scn008TaskA(UINT32 arg)
{
    (VOID)arg;
    g_traceFlag[0] = 1;
    LOS_TaskDelay(3);
    g_traceFlag[1] = 1;
    (VOID)LOS_SemPost(g_traceSem[0]);
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: Trace; expects OK/aTid/TRUE, frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 aTid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx, idxNext;
    const TraceEventFrame *anchor = NULL;

    testTid = LOS_CurTaskIDGet();
    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;

    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn008A", (TSK_ENTRY_FUNC)Scn008TaskA, (TASK_PRIO_TEST - 5),
                             (TASK_STACK_SIZE_TEST), &aTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SemPend(g_traceSem[0], 50);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idx = TraceScnIndex(frames, frameCnt, TASK_DELAY, aTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], 3, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), aTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);

    anchor = &frames[idx];
    idxNext = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, testTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxNext].curTask), aTid, TRACE_SCN_TID_OF(frames[idxNext].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[0], TASK_PRIO_TEST - 5, frames[idxNext].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[1], OS_TASK_STATUS_DELAY, frames[idxNext].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[2], TASK_PRIO_TEST, frames[idxNext].params[2], EXIT);

    idxNext = TraceScnAfter(frames, frameCnt, &frames[idx], TASK_RESUME, aTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxNext].curTask),
                          aTid,
                          TRACE_SCN_TID_OF(frames[idxNext].curTask),
                          EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxNext], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL((UINT32)frames[idxNext].curTime, (UINT32)frames[idx].curTime, 0, EXIT);

    idx = TraceScnAfter(frames, frameCnt, &frames[idxNext], TASK_SWITCH, aTid);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], TASK_PRIO_TEST - 5, frames[idx].params[2], EXIT);

    idx = 0;
    while (idx < (INT32)frameCnt) {
        if ((frames[idx].eventType == TASK_RESUME) && (TRACE_SCN_TID_OF(frames[idx].identity) == testTid) &&
            (TRACE_SCN_TID_OF(frames[idx].curTask) == aTid)) {
            break;
        }
        idx++;
    }
    ICUNIT_GOTO_NOT_EQUAL(idx, (INT32)frameCnt, idx, EXIT);

    anchor = &frames[idx];
    idxNext = TraceScnAfter(frames, frameCnt, anchor, TASK_DELAY, aTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[0], 100, frames[idxNext].params[0], EXIT);

    idx = TraceScnAfter(frames, frameCnt, &frames[idxNext], TASK_SWITCH, testTid);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), aTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], OS_TASK_STATUS_DELAY, frames[idx].params[1], EXIT);

    idx = 0;
    while (idx < (INT32)frameCnt) {
        if ((frames[idx].eventType == TASK_SWITCH) && (TRACE_SCN_TID_OF(frames[idx].curTask) == testTid) &&
            ((frames[idx].params[1] & (OS_TASK_STATUS_PEND | OS_TASK_STATUS_PEND_TIME)) ==
             (OS_TASK_STATUS_PEND | OS_TASK_STATUS_PEND_TIME))) {
            break;
        }
        idx++;
    }
    ICUNIT_GOTO_NOT_EQUAL(idx, (INT32)frameCnt, idx, EXIT);

    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[1], 1, g_traceFlag[1], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace008(VOID)
{
    TEST_ADD_CASE("ItLosTrace008", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
