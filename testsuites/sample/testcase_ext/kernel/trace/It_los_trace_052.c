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
    UINT32 noisePerGap;
    UINT32 targetCnt;
    UINT32 semAliveCtrl = 0;
    UINT32 semAliveExp = 0;
    UINT32 noiseCntExp = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    testTid = LOS_CurTaskIDGet();

    head = LOS_TraceRecordGet();
    ICUNIT_ASSERT_NOT_EQUAL(head, NULL, 0);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;

    ret = TraceScnSessionBegin(0x1FF0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    noisePerGap = cap / 2;
    for (i = 0; i < 8; i++) {
        UINT32 j;
        for (j = 0; j < noisePerGap; j++) {
            LOS_TRACE(TASK_DELAY, testTid, 1);
        }
        LOS_TRACE(SEM_POST, 0x777, 0, 0);
    }
    for (i = 0; i < cap * 2; i++) {
        LOS_TRACE(TASK_DELAY, testTid, 1);
    }
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    semAliveCtrl = TraceScnCount(frames, frameCnt, SEM_POST, 0x777);
    ICUNIT_GOTO_EQUAL(semAliveCtrl < 8, TRUE, semAliveCtrl, EXIT);

    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (i = 0; i < 8; i++) {
        UINT32 j;
        for (j = 0; j < noisePerGap; j++) {
            LOS_TRACE(TASK_DELAY, testTid, 1);
        }
        LOS_TRACE(SEM_POST, 0x777, 0, 0);
    }
    for (i = 0; i < cap * 2; i++) {
        LOS_TRACE(TASK_DELAY, testTid, 1);
    }
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    semAliveExp = TraceScnCount(frames, frameCnt, SEM_POST, 0x777);
    targetCnt = TraceScnCountValid(frames, frameCnt);
    noiseCntExp = 0;
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != 0) && (frames[i].eventType != SEM_POST)) {
            noiseCntExp++;
        }
    }
    ICUNIT_GOTO_EQUAL(semAliveExp, 8, semAliveExp, EXIT);
    ICUNIT_GOTO_EQUAL(targetCnt, 8, targetCnt, EXIT);
    ICUNIT_GOTO_EQUAL(noiseCntExp, 0, noiseCntExp, EXIT);

EXIT:
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace052(VOID)
{
    TEST_ADD_CASE("ItLosTrace052", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
