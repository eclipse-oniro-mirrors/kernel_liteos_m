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
    UINT32 round;
    UINT32 cap;
    static UINT32 snapA[64];
    static UINT32 snapB[64];
    UINT32 snapCnt;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    testTid = LOS_CurTaskIDGet();

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceRecordDump(FALSE);

    for (i = 0; i < 20; i++) {
        LOS_TRACE(TASK_DELAY, testTid, 1);
    }
    LOS_TraceStop();

    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    cap = frameCnt;
    {
        UINT32 valid = 0;
        for (i = 0; i < frameCnt; i++) {
            if (frames[i].eventType != 0) {
                valid++;
            }
        }
        ICUNIT_GOTO_EQUAL(valid >= 20, TRUE, valid, EXIT);
        snapCnt = valid;
        for (i = 0; i < frameCnt && i < 64; i++) {
            snapA[i] = frames[i].eventType ^ (frames[i].curTask << 8) ^ ((UINT32)frames[i].identity << 16) ^
                       frames[i].params[0];
        }
    }

    for (round = 0; round < 2; round++) {
        if (round == 1) {
            LOS_TaskDelay(5);
        }
        head = LOS_TraceRecordGet();
        ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
        frames = TraceScnFrames(head, &frameCnt);
        ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
        ICUNIT_GOTO_EQUAL(frameCnt, cap, frameCnt, EXIT);
        for (i = 0; i < frameCnt && i < 64; i++) {
            snapB[i] = frames[i].eventType ^ (frames[i].curTask << 8) ^ ((UINT32)frames[i].identity << 16) ^
                       frames[i].params[0];
            ICUNIT_GOTO_EQUAL(snapB[i], snapA[i], i, EXIT);
        }
        LOS_TraceRecordDump(FALSE);
    }
    (VOID)snapCnt;

EXIT:
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace053(VOID)
{
    TEST_ADD_CASE("ItLosTrace053", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
