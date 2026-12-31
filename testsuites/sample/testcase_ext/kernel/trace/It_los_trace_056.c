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
    UINT32 txTid;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;
    UINT32 userCnt = 0;

    txTid = LOS_CurTaskIDGet();

    ret = TraceScnSessionBegin(TRACE_USER_DEFAULT_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    for (i = 1; i <= 5; i++) {
        LOS_TRACE_EASY(i, txTid + i * 0x100, 0xA0 + i, 0xB0 + i, 0xC0 + i);
    }

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType >= TRACE_USER_DEFAULT_FLAG) {
            userCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(userCnt, 5, userCnt, EXIT);

    for (i = 1; i <= 5; i++) {
        idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | i, txTid + i * 0x100, 0);
        ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[0], 0xA0 + i, frames[idx].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[1], 0xB0 + i, frames[idx].params[1], EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[2], 0xC0 + i, frames[idx].params[2], EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask),
                          txTid,
                          TRACE_SCN_TID_OF(frames[idx].curTask),
                          EXIT );
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
        ICUNIT_GOTO_EQUAL((UINT32)frames[idx].core.paramCount, 3, frames[idx].core.paramCount, EXIT);
#endif
    }

EXIT:
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace056(VOID)
{
    TEST_ADD_CASE("ItLosTrace056", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
