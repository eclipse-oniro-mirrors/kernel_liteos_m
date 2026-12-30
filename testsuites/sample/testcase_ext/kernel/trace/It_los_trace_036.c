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
    UINT32 sem = (UINT32)-1;
    UINT32 i;
    static const UINT32 prePostCount[4] = {0, 1, 2, 3};
    static const UINT32 prePendCount[4] = {4, 3, 2, 1};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    for (i = 0; i < 4; i++) {
        ret = LOS_SemPost(sem);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    }

    for (i = 0; i < 4; i++) {
        ret = LOS_SemPend(sem, LOS_NO_WAIT);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    }

    ret = LOS_SemPend(sem, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_SEM_UNAVAILABLE, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idx = TraceScnIndex(frames, frameCnt, SEM_CREATE, sem, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 0, frames[idx].params[1], EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_POST, sem), 4, 4, EXIT);
    for (i = 0; i < 4; i++) {
        idx = TraceScnIndex(frames, frameCnt, SEM_POST, sem, i);
        ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[1], prePostCount[i], frames[idx].params[1], EXIT);
    }

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_PEND, sem), 5, 5, EXIT);
    for (i = 0; i < 4; i++) {
        idx = TraceScnIndex(frames, frameCnt, SEM_PEND, sem, i);
        ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[0], prePendCount[i], frames[idx].params[0], EXIT);
    }
    idx = TraceScnIndex(frames, frameCnt, SEM_PEND, sem, 4);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], 0, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], LOS_NO_WAIT, frames[idx].params[1], EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 10, 10, EXIT);

EXIT:
    (VOID)LOS_SemDelete(sem);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace036(VOID)
{
    TEST_ADD_CASE("ItLosTrace036", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
