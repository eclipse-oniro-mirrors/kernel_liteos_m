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
    UINT32 markCnt = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    testTid = LOS_CurTaskIDGet();

    ret = TraceScnSessionBegin(TRACE_DEFAULT_MASK);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;

    for (i = 0; i < cap - 5; i++) {
        LOS_TRACE(TASK_DELAY, testTid, 1);
    }

    for (i = 0; i < 3; i++) {
        LOS_TRACE_EASY(0xF1, 0xDEAD);
    }

    LOS_TraceStop();

    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    markCnt = TraceScnCount(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x1, 0xDEAD);
    ICUNIT_GOTO_EQUAL(markCnt, 3, markCnt, EXIT);
    {
        UINT32 order[3];
        UINT32 k;
        UINT32 hits = 0;
        for (i = 0; (i < frameCnt) && (hits < 3); i++) {
            if ((frames[i].eventType == (TRACE_USER_DEFAULT_FLAG | 0x1)) &&
                (TRACE_SCN_TID_OF(frames[i].identity) == 0xDEAD)) {
                order[hits++] = i;
            }
        }
        for (k = 1; k < hits; k++) {
            ICUNIT_GOTO_EQUAL(frames[order[k]].eventCount - frames[order[k - 1]].eventCount, 1, k, EXIT);
        }
    }
    {
        UINT32 hasLoadBefore = 0;
        INT32 lastMark = -1;
        for (i = 0; i < frameCnt; i++) {
            if ((frames[i].eventType == (TRACE_USER_DEFAULT_FLAG | 0x1)) &&
                (TRACE_SCN_TID_OF(frames[i].identity) == 0xDEAD)) {
                lastMark = (INT32)i;
            }
        }
        ICUNIT_GOTO_NOT_EQUAL(lastMark, -1, lastMark, EXIT);
        for (i = 0; i < (UINT32)lastMark; i++) {
            if ((frames[i].eventType == TASK_DELAY) && (TRACE_SCN_TID_OF(frames[i].identity) == testTid)) {
                hasLoadBefore = 1;
                break;
            }
        }
        ICUNIT_GOTO_EQUAL(hasLoadBefore, 1, hasLoadBefore, EXIT);
    }

    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x1, 0xDEAD), 3, 3, EXIT);

EXIT:
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace054(VOID)
{
    TEST_ADD_CASE("ItLosTrace054", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
