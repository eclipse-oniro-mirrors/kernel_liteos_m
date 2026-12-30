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
    UINT32 q1 = (UINT32)-1;
    UINT32 q2 = (UINT32)-1;
    UINT32 a1 = 0xD1, a2 = 0xD2;
    UINT32 b1 = 0xE1, b2 = 0xE2;
    UINT32 rbuf = 0;
    UINT32 readSize;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    ret = TraceScnSessionBegin(TRACE_QUE_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn037a", 2, &q1, 0, 4); /* 2: len; 4: msgSize */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn037b", 2, &q2, 0, 4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(q1, q2, q1, EXIT);

    ret = LOS_QueueWriteCopy(q1, &a1, sizeof(UINT32), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(q2, &b1, sizeof(UINT32), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(q1, &a2, sizeof(UINT32), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    readSize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(q1, &rbuf, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rbuf, a1, rbuf, EXIT);
    ret = LOS_QueueWriteCopy(q2, &b2, sizeof(UINT32), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    readSize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(q2, &rbuf, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rbuf, b1, rbuf, EXIT);
    readSize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(q1, &rbuf, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rbuf, a2, rbuf, EXIT);
    readSize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(q2, &rbuf, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rbuf, b2, rbuf, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, q1), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, q2), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_RW, TRACE_SCN_ID_ANY), 8, 8, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_RW, q1), 4, 4, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_RW, q2), 4, 4, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != QUEUE_RW) ||
            ((frames[i].identity != q1) && (frames[i].identity != q2))) {
            continue;
        }
        if (frames[i].params[2] == OS_QUEUE_WRITE_TAIL) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask),
                              LOS_CurTaskIDGet(),
                              TRACE_SCN_TID_OF(frames[i].curTask),
                              EXIT);
        } else if (frames[i].params[2] == OS_QUEUE_READ_HEAD) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask),
                              LOS_CurTaskIDGet(),
                              TRACE_SCN_TID_OF(frames[i].curTask),
                              EXIT);
        }
    }

    {
        UINT32 lastId = 0;
        UINT32 switchCnt = 0;
        for (i = 0; i < frameCnt; i++) {
            if (frames[i].eventType != QUEUE_RW) {
                continue;
            }
            if ((lastId != 0) && (frames[i].identity != lastId)) {
                switchCnt++;
            }
            lastId = frames[i].identity;
        }
        ICUNIT_GOTO_NOT_EQUAL(switchCnt, 0, switchCnt, EXIT);
    }

EXIT:
    (VOID)LOS_QueueDelete(q1);
    (VOID)LOS_QueueDelete(q2);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace037(VOID)
{
    TEST_ADD_CASE("ItLosTrace037", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
