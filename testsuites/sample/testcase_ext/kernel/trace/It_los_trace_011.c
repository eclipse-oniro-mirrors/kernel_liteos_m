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


static CHAR g_scn011Order[4];
static volatile UINT32 g_scn011Idx;

static UINT32 Scn011TaskA(UINT32 arg)
{
    (VOID)arg;
    g_scn011Order[g_scn011Idx++] = 'A';
    (VOID)LOS_SemPost(g_traceSem[0]);
    LOS_TaskDelay(100);
    return 0;
}

static UINT32 Scn011TaskB(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[0], 50);
    g_scn011Order[g_scn011Idx++] = 'B';
    (VOID)LOS_SemPost(g_traceSem[1]);
    LOS_TaskDelay(100);
    return 0;
}

static UINT32 Scn011TaskC(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[1], 50);
    g_scn011Order[g_scn011Idx++] = 'C';
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: Trace; expects OK/aTid/testTid/..., frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 aTid = (UINT32)-1;
    UINT32 bTid = (UINT32)-1;
    UINT32 cTid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 swIdx[8];
    UINT32 swCnt = 0;
    UINT32 i;
    static const UINT32 taskPrio[3] = {TASK_PRIO_TEST - 5, TASK_PRIO_TEST - 4, TASK_PRIO_TEST - 3};
    UINT32 taskIds[3];

    testTid = LOS_CurTaskIDGet();
    g_scn011Idx = 0;
    g_scn011Order[0] = '\0';
    g_scn011Order[1] = '\0';
    g_scn011Order[2] = '\0';

    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[1]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn011A", (TSK_ENTRY_FUNC)Scn011TaskA, (taskPrio[0]),
                             (TASK_STACK_SIZE_TEST), &aTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn011B", (TSK_ENTRY_FUNC)Scn011TaskB, (taskPrio[1]),
                             (TASK_STACK_SIZE_TEST), &bTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn011C", (TSK_ENTRY_FUNC)Scn011TaskC, (taskPrio[2]),
                             (TASK_STACK_SIZE_TEST), &cTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskIds[0] = aTid;
    taskIds[1] = bTid;
    taskIds[2] = cTid;

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (i = 0; (i < frameCnt) && (swCnt < 8); i++) {
        if (frames[i].eventType != TASK_SWITCH) {
            continue;
        }
        if ((TRACE_SCN_TID_OF(frames[i].curTask) == testTid) &&
            ((TRACE_SCN_TID_OF(frames[i].identity) == aTid) || (TRACE_SCN_TID_OF(frames[i].identity) == bTid) ||
             (TRACE_SCN_TID_OF(frames[i].identity) == cTid))) {
            swIdx[swCnt++] = (INT32)i;
        } else if ((TRACE_SCN_TID_OF(frames[i].identity) == testTid) &&
            ((TRACE_SCN_TID_OF(frames[i].curTask) == aTid) || (TRACE_SCN_TID_OF(frames[i].curTask) == bTid) ||
             (TRACE_SCN_TID_OF(frames[i].curTask) == cTid))) {
            swIdx[swCnt++] = (INT32)i;
        }
    }
    ICUNIT_GOTO_EQUAL(swCnt, 6, swCnt, EXIT);

    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[0]].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[swIdx[0]].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[0]].identity), aTid, frames[swIdx[0]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[1]].curTask),
                      aTid,
                      TRACE_SCN_TID_OF(frames[swIdx[1]].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[1]].identity), testTid, frames[swIdx[1]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[2]].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[swIdx[2]].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[2]].identity), bTid, frames[swIdx[2]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[3]].curTask),
                      bTid,
                      TRACE_SCN_TID_OF(frames[swIdx[3]].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[3]].identity), testTid, frames[swIdx[3]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[4]].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[swIdx[4]].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[4]].identity), cTid, frames[swIdx[4]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[5]].curTask),
                      cTid,
                      TRACE_SCN_TID_OF(frames[swIdx[5]].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[5]].identity), testTid, frames[swIdx[5]].identity, EXIT);

    ICUNIT_GOTO_EQUAL(frames[swIdx[0]].params[0], TASK_PRIO_TEST, frames[swIdx[0]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[0]].params[1], OS_TASK_STATUS_READY, frames[swIdx[0]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[0]].params[2], taskPrio[0], frames[swIdx[0]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[1]].params[0], taskPrio[0], frames[swIdx[1]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[1]].params[1], OS_TASK_STATUS_DELAY, frames[swIdx[1]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[1]].params[2], TASK_PRIO_TEST, frames[swIdx[1]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[2]].params[0], TASK_PRIO_TEST, frames[swIdx[2]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[2]].params[2], taskPrio[1], frames[swIdx[2]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[3]].params[0], taskPrio[1], frames[swIdx[3]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[3]].params[1], OS_TASK_STATUS_DELAY, frames[swIdx[3]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[4]].params[0], TASK_PRIO_TEST, frames[swIdx[4]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[4]].params[2], taskPrio[2], frames[swIdx[4]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[5]].params[0], taskPrio[2], frames[swIdx[5]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[5]].params[1], OS_TASK_STATUS_DELAY, frames[swIdx[5]].params[1], EXIT);

    for (i = 0; i < 3; i++) {
        INT32 idxCreate = TraceScnIndex(frames, frameCnt, TASK_CREATE, taskIds[i], 0);
        ICUNIT_GOTO_NOT_EQUAL(idxCreate, -1, idxCreate, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idxCreate].params[0], OS_TASK_STATUS_SUSPEND, frames[idxCreate].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[idxCreate].params[1], taskPrio[i], frames[idxCreate].params[1], EXIT);
        ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[idxCreate], TASK_RESUME, taskIds[i]);
        ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    }

    ICUNIT_GOTO_EQUAL(g_scn011Order[0], 'A', g_scn011Order[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_scn011Order[1], 'B', g_scn011Order[1], EXIT);
    ICUNIT_GOTO_EQUAL(g_scn011Order[2], 'C', g_scn011Order[2], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    (VOID)LOS_TaskDelete(cTid);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    (VOID)LOS_SemDelete(g_traceSem[1]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace011(VOID)
{
    TEST_ADD_CASE("ItLosTrace011", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
