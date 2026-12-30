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


#define SCN061_ID_T0 0xE0
#define SCN061_ID_TF 0xEF
#define SCN061_ID_AL 0xEA


/* Summary: TRACE_EASY/TraceStop/TraceRecordGet(0x0); expects OK, head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 sem = (UINT32)-1;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    ret = LOS_SemCreate(1, &sem);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TRACE_EASY(0x0, SCN061_ID_T0);
    LOS_TRACE_EASY(0xF, SCN061_ID_TF);
    LOS_TRACE_EASY(0x11, SCN061_ID_AL);
    LOS_TRACE_EASY(0x803, 0xE3);
    ret = LOS_SemPost(sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idx = TraceScnIndex(frames, frameCnt, 0xFFFFFFF0, SCN061_ID_T0, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    idx = TraceScnIndex(frames, frameCnt, 0xFFFFFFFF, SCN061_ID_TF, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x1, SCN061_ID_AL, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x3, 0xE3, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    idx = TraceScnIndex(frames, frameCnt, SEM_POST, sem, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].identity, sem, frames[idx].identity, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == 0) {
            continue;
        }
        if (frames[i].eventType >= TRACE_USER_DEFAULT_FLAG) {
            ICUNIT_GOTO_EQUAL(frames[i].eventType < 0x10000, FALSE, frames[i].eventType, EXIT);
        } else {
            ICUNIT_GOTO_EQUAL(frames[i].eventType < 0x10000, TRUE, frames[i].eventType, EXIT);
        }
    }

EXIT:
    (VOID)LOS_SemDelete(sem);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace061(VOID)
{
    TEST_ADD_CASE("ItLosTrace061", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
