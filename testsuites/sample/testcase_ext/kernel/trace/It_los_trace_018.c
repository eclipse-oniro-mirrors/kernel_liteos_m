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
    UINT32 deadId = (UINT32)-1;
    UINT32 outOfRangeId;
    UINT32 i;
    UINT32 deleteUsedCnt = 0;
    UINT32 deleteUnusedCnt = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    ret = LOS_QueueCreate("scn018d", 2, &deadId, 0, 8);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_QueueDelete(deadId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = TraceScnSessionBegin(TRACE_QUE_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_QueueCreate("scn018", 2, NULL, 0, 8);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn018", 0, &queueId, 0, 8);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn018", 2, &queueId, 0, 0xFFFF);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_QueueCreate("scn018q", 2, &queueId, 0, 8);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    outOfRangeId = (UINT32)LOSCFG_BASE_IPC_QUEUE_LIMIT;
    ret = LOS_QueueDelete(outOfRangeId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_QueueDelete(deadId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, TRACE_SCN_ID_ANY), 1, 1, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType != QUEUE_DELETE) {
            continue;
        }
        if (frames[i].params[0] == LOS_USED) {
            deleteUsedCnt++;
        } else if (frames[i].params[0] == LOS_UNUSED) {
            deleteUnusedCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(deleteUsedCnt, 1, deleteUsedCnt, EXIT);
    ICUNIT_GOTO_EQUAL(deleteUnusedCnt, 2, deleteUnusedCnt, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_DELETE, TRACE_SCN_ID_ANY), 3, 3, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == QUEUE_DELETE) && (frames[i].identity == queueId) &&
            (frames[i].params[0] == LOS_USED)) {
            break;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(i, frameCnt, i, EXIT);

EXIT:
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace018(VOID)
{
    TEST_ADD_CASE("ItLosTrace018", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
