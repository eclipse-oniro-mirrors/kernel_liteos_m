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
    UINT32 queueId = (UINT32)-1;
    static UINT32 msgM1 = 0xB1;
    static UINT32 msgM2 = 0xB2;
    static UINT32 msgM0 = 0xB0;
    static UINT32 msgM3 = 0xB3;
    UINT32 readVal = 0;
    UINT32 readSize = sizeof(UINT32);
    UINT32 i;
    UINT32 writeSeq[4];
    UINT32 writeCnt = 0;
    UINT32 readCnt = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    ret = TraceScnSessionBegin(TRACE_QUE_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_QueueCreate("scn032q", 4, &queueId, 0, 8); /* 4: len; 8: msgSize */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(queueId, &msgM1, sizeof(UINT32), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(queueId, &msgM2, sizeof(UINT32), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteHeadCopy(queueId, &msgM0, 6, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWrite(queueId, &msgM3, sizeof(UINT32 *), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_QueueReadCopy(queueId, &readVal, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(readVal, msgM0, readVal, EXIT);
    ret = LOS_QueueReadCopy(queueId, &readVal, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(readVal, msgM1, readVal, EXIT);
    ret = LOS_QueueReadCopy(queueId, &readVal, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(readVal, msgM2, readVal, EXIT);
    ret = LOS_QueueReadCopy(queueId, &readVal, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(readVal, (UINT32)&msgM3, readVal, EXIT);
    ICUNIT_GOTO_EQUAL(*(UINT32 *)(UINTPTR)readVal, msgM3, *(UINT32 *)(UINTPTR)readVal, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_RW, queueId), 8, 8, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, QUEUE_CREATE, queueId, 0), -1, 0, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != QUEUE_RW) || (frames[i].identity != queueId)) {
            continue;
        }
        if (frames[i].params[2] == OS_QUEUE_READ_HEAD) {
            readCnt++;
        } else {
            ICUNIT_GOTO_EQUAL(writeCnt < 4, TRUE, writeCnt, EXIT);
            writeSeq[writeCnt] = i;
            writeCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(writeCnt, 4, writeCnt, EXIT);
    ICUNIT_GOTO_EQUAL(readCnt, 4, readCnt, EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[0]].params[2], OS_QUEUE_WRITE_TAIL, frames[writeSeq[0]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[1]].params[2], OS_QUEUE_WRITE_TAIL, frames[writeSeq[1]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[2]].params[2], OS_QUEUE_WRITE_HEAD, frames[writeSeq[2]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[3]].params[2], OS_QUEUE_WRITE_TAIL, frames[writeSeq[3]].params[2], EXIT);

    idx = -1;
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == QUEUE_RW) && (frames[i].identity == queueId) &&
            (frames[i].params[2] == OS_QUEUE_READ_HEAD)) {
            idx = (INT32)i;
            break;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[writeSeq[2]], &frames[idx]), TRUE, 0, EXIT);

    ICUNIT_GOTO_EQUAL(frames[writeSeq[3]].params[1], sizeof(UINT32 *), frames[writeSeq[3]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[0]].params[1], sizeof(UINT32), frames[writeSeq[0]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[1]].params[1], sizeof(UINT32), frames[writeSeq[1]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[2]].params[1], 6, frames[writeSeq[2]].params[1], EXIT);

EXIT:
    (VOID)LOS_QueueDelete(queueId);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace032(VOID)
{
    TEST_ADD_CASE("ItLosTrace032", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
