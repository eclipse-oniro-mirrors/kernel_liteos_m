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


static UINT32 Scn012TaskD(UINT32 arg)
{
    (VOID)arg;
    if (arg == 1) {
        g_traceFlag[0] = 1;
    } else {
        g_traceFlag[1] = 1;
    }
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: TraceStop/TraceRecordGet/TraceStart/OsTraceIsEnable; expects OK/validCnt/TRUE, head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 d1Tid = (UINT32)-1;
    UINT32 d2Tid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 i;
    UINT32 baseEventCount = 0;
    UINT32 validCnt = 0;

    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    for (i = 0; i < frameCnt; i++) {
#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
        if ((frames[i].eventType != 0) && (frames[i].eventCount > baseEventCount)) {
            baseEventCount = frames[i].eventCount;
        }
#endif
    }
    validCnt = TraceScnCountValid(frames, frameCnt);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn012TaskD;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 5;
    taskParam.pcName = "scn012D1";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    taskParam.uwArg = 1;
    ret = LOS_TaskCreate(&d1Tid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();

    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_CREATE, d1Tid), 0, d1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_RESUME, d1Tid), 0, d1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_SWITCH, d1Tid), 0, d1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_DELAY, d1Tid), 0, d1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), validCnt, 0, EXIT);

    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(OsTraceIsEnable(), TRUE, 0, EXIT);
    taskParam.pcName = "scn012D2";
    taskParam.uwArg = 0;
    ret = LOS_TaskCreate(&d2Tid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();

    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    i = (UINT32)TraceScnIndex(frames, frameCnt, TASK_CREATE, d2Tid, 0);
    ICUNIT_GOTO_NOT_EQUAL((INT32)i, -1, i, EXIT);
    ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[i], TASK_RESUME, d2Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[i], TASK_SWITCH, d2Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[i], TASK_DELAY, d2Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
    ICUNIT_GOTO_EQUAL(frames[i].eventCount > baseEventCount, TRUE, frames[i].eventCount, EXIT);
#endif
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_CREATE, d1Tid), 0, d1Tid, EXIT);

    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[1], 1, g_traceFlag[1], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(d1Tid);
    (VOID)LOS_TaskDelete(d2Tid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace012(VOID)
{
    TEST_ADD_CASE("ItLosTrace012", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
