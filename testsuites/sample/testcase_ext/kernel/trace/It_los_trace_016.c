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


static UINT32 Scn016TaskA(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPost(g_traceSem[0]);
    return 0;
}

static UINT32 Scn016TaskB(UINT32 arg)
{
    (VOID)arg;
    LOS_TaskDelay(1000);
    return 0;
}

/* Summary: TraceStop/TraceRecordGet; expects OK/2/&frames[idx]), head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 aTid = (UINT32)-1;
    UINT32 bTid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;
    INT32 idxDel;

    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn016A", (TSK_ENTRY_FUNC)Scn016TaskA, (TASK_PRIO_TEST - 5),
                             (TASK_STACK_SIZE_TEST), &aTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_traceSem[0], 50);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn016B", (TSK_ENTRY_FUNC)Scn016TaskB, (TASK_PRIO_TEST + 1),
                             (TASK_STACK_SIZE_TEST), &bTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TaskSuspend(bTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TaskDelete(bTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_CREATE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, TRACE_SCN_ID_ANY, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], OS_TASK_STATUS_SUSPEND, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST - 5, frames[idx].params[1], EXIT);
    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, TRACE_SCN_ID_ANY, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST + 1, frames[idx].params[1], EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    idx = TraceScnIndex(frames, frameCnt, TASK_DELETE, TRACE_SCN_ID_ANY, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask),
                      aTid,
                      TRACE_SCN_TID_OF(frames[idx].curTask),
                      EXIT );
    idxDel = idx;
    idx = TraceScnIndex(frames, frameCnt, TASK_DELETE, TRACE_SCN_ID_ANY, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask),
                      LOS_CurTaskIDGet(),
                      TRACE_SCN_TID_OF(frames[idx].curTask),
                      EXIT );
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxDel], &frames[idx]), TRUE, 0, EXIT);
    ret = (UINT32)TraceScnIndex(frames, frameCnt, TASK_SUSPEND, bTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[ret], &frames[idx]), TRUE, 0, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace016(VOID)
{
    TEST_ADD_CASE("ItLosTrace016", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
