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


/* @brief Tests Testcase. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 i;
    UINT32 flip;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 validCnt;
    UINT32 priosetCnt;
    UINT32 slot;

    testTid = LOS_CurTaskIDGet();

    ret = TraceScnSessionBegin(TRACE_MEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 5);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    validCnt = 0;
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != 0) && ((frames[i].eventType & 0xF0) == TRACE_TASK_FLAG)) {
            validCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(validCnt, 0, validCnt, EXIT);

    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 5);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    priosetCnt = TraceScnCount(frames, frameCnt, TASK_PRIOSET, testTid);
    ICUNIT_GOTO_NOT_EQUAL(priosetCnt, 0, priosetCnt, EXIT);

    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 10);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    validCnt = TraceScnCountValid(frames, frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(validCnt, 0, validCnt, EXIT);
    slot = 0;
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == 0) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), 0, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
            ICUNIT_GOTO_EQUAL(frames[i].identity, 0, frames[i].identity, EXIT);
            ICUNIT_GOTO_EQUAL(frames[i].params[0], 0, frames[i].params[0], EXIT);
            slot++;
        }
    }
    ICUNIT_GOTO_EQUAL(slot, frameCnt - validCnt, slot, EXIT);

    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (flip = 0; flip < 30; flip++) {
        (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST - 10);    /* 15 */
        (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST - 10 + 1); /* 16 */
    }
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), frameCnt, frameCnt, EXIT);
    priosetCnt = TraceScnCount(frames, frameCnt, TASK_PRIOSET, testTid);
    ICUNIT_GOTO_EQUAL(priosetCnt <= frameCnt, TRUE, priosetCnt, EXIT);
    ICUNIT_GOTO_EQUAL(priosetCnt < 60, TRUE, priosetCnt, EXIT);
    {
        UINT32 order[128];
        UINT32 ordCnt = 0;
        UINT32 a, b;
        for (i = 0; (i < frameCnt) && (ordCnt < 128); i++) {
            if ((frames[i].eventType == TASK_PRIOSET) && (TRACE_SCN_TID_OF(frames[i].identity) == testTid)) {
                order[ordCnt++] = i;
            }
        }
        ICUNIT_GOTO_NOT_EQUAL(ordCnt, 0, ordCnt, EXIT);
#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
        for (a = 1; a < ordCnt; a++) {
            UINT32 key = order[a];
            for (b = a; (b > 0) && (frames[order[b - 1]].eventCount > frames[key].eventCount); b--) {
                order[b] = order[b - 1];
            }
            order[b] = key;
        }
        for (a = 1; a < ordCnt; a++) {
            ICUNIT_GOTO_EQUAL(frames[order[a - 1]].eventCount < frames[order[a]].eventCount, TRUE, a, EXIT);
            ICUNIT_GOTO_EQUAL(frames[order[a - 1]].curTime <= frames[order[a]].curTime, TRUE, a, EXIT);
        }
#endif
    }

EXIT:
    (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace014(VOID)
{
    TEST_ADD_CASE("ItLosTrace014", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
