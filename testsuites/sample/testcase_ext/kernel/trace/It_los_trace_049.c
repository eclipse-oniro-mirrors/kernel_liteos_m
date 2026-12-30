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
    UINT32 cap;
    UINT32 loadCnt;
    UINT32 validCnt;
    UINT32 taskDelayCnt;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    testTid = LOS_CurTaskIDGet();

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINT32)head->frameSize, (UINT32)sizeof(TraceEventFrame), head->frameSize, EXIT);
    ICUNIT_GOTO_EQUAL((UINT32)head->frameOffset,
                      (UINT32)(head->objOffset + head->objSize * LOSCFG_TRACE_OBJ_MAX_NUM),
                      head->frameOffset, EXIT);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;

    loadCnt = cap + 20;
    for (i = 0; i < loadCnt; i++) {
        LOS_TRACE(TASK_DELAY, testTid, 1);
        if ((i % 10) == 9) {
            LOS_TaskDelay(1);
        }
    }

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(frameCnt, cap, frameCnt, EXIT);

    validCnt = 0;
    taskDelayCnt = 0;
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == 0) {
            continue;
        }
        validCnt++;
        if ((frames[i].eventType == TASK_DELAY) && (TRACE_SCN_TID_OF(frames[i].identity) == testTid)) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), testTid, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
            taskDelayCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(validCnt, cap, validCnt, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(taskDelayCnt, 0, taskDelayCnt, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == TASK_DELAY) && (TRACE_SCN_TID_OF(frames[i].identity) == testTid)) {
            ICUNIT_GOTO_EQUAL(frames[i].params[0], 1, frames[i].params[0], EXIT);
        }
    }

    LOS_TraceRecordDump(FALSE);

EXIT:
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace049(VOID)
{
    TEST_ADD_CASE("ItLosTrace049", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
