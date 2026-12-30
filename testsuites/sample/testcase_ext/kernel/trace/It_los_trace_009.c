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


static UINT32 Scn009TaskB(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[0], 100);
    g_traceFlag[0] = 1;
    LOS_TaskDelay(100);
    return 0;
}

static UINT32 Scn009TaskC(UINT32 arg)
{
    (VOID)arg;
    g_traceFlag[1] = 1;
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: CurTaskPriSet(TASK_PRIO_TEST - 1); expects OK/testTid/&frames[idxNext])/..., frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 bTid = (UINT32)-1;
    UINT32 cTid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx, idxNext, idxFirst;
    const TraceEventFrame *anchor = NULL;

    testTid = LOS_CurTaskIDGet();
    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;

    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 10); /* 10: 25->15 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 3); /* 3: 15->22 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn009B", (TSK_ENTRY_FUNC)Scn009TaskB, (TASK_PRIO_TEST - 6),
                             (TASK_STACK_SIZE_TEST), &bTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TaskPriSet(bTid, 5);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SemPost(g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn009C", (TSK_ENTRY_FUNC)Scn009TaskC, (TASK_PRIO_TEST - 2),
                             (TASK_STACK_SIZE_TEST), &cTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TaskPriSet(cTid, 6);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idx = TraceScnIndex(frames, frameCnt, TASK_PRIOSET, testTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), testTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], OS_TASK_STATUS_RUNNING, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], TASK_PRIO_TEST - 10, frames[idx].params[2], EXIT);

    idxNext = TraceScnIndex(frames, frameCnt, TASK_PRIOSET, testTid, 1);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[0], OS_TASK_STATUS_RUNNING, frames[idxNext].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[1], TASK_PRIO_TEST - 10, frames[idxNext].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[2], TASK_PRIO_TEST - 3, frames[idxNext].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idx], &frames[idxNext]), TRUE, 0, EXIT);

    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, bTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST - 6, frames[idx].params[1], EXIT);

    anchor = &frames[idx];
    idxNext = TraceScnAfter(frames, frameCnt, anchor, TASK_PRIOSET, bTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[0], (OS_TASK_STATUS_PEND | OS_TASK_STATUS_PEND_TIME),
                      frames[idxNext].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[1], TASK_PRIO_TEST - 6, frames[idxNext].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[2], 5, frames[idxNext].params[2], EXIT);

    idxFirst = TraceScnAfter(frames, frameCnt, &frames[idxNext], TASK_RESUME, bTid);
    ICUNIT_GOTO_NOT_EQUAL(idxFirst, -1, idxFirst, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxFirst].params[1], 5, frames[idxFirst].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxFirst].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[idxFirst].curTask),
                      EXIT);

    idx = TraceScnAfter(frames, frameCnt, &frames[idxFirst], TASK_SWITCH, bTid);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), testTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], TASK_PRIO_TEST - 3, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], OS_TASK_STATUS_READY, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], 5, frames[idx].params[2], EXIT);

    idx = TraceScnIndex(frames, frameCnt, TASK_PRIOSET, cTid, 0);
    ICUNIT_GOTO_EQUAL(idx, -1, idx, EXIT);

    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, cTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST - 2, frames[idx].params[1], EXIT);
    idxNext = TraceScnAfter(frames, frameCnt, &frames[idx], TASK_RESUME, cTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    idx = TraceScnAfter(frames, frameCnt, &frames[idxNext], TASK_SWITCH, cTid);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), testTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], 6, frames[idx].params[2], EXIT);

    ret = LOS_TaskPriGet(bTid);
    ICUNIT_GOTO_EQUAL(ret, 5, ret, EXIT);
    ret = LOS_TaskPriGet(cTid);
    ICUNIT_GOTO_EQUAL(ret, 6, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[1], 1, g_traceFlag[1], EXIT);

EXIT:
    (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST);
    (VOID)LOS_TaskDelete(bTid);
    (VOID)LOS_TaskDelete(cTid);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace009(VOID)
{
    TEST_ADD_CASE("ItLosTrace009", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
