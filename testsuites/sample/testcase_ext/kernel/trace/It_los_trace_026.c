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
    VOID *q = NULL;
    VOID *leak = NULL;
    LOS_MEM_POOL_STATUS st1 = {0};
    LOS_MEM_POOL_STATUS st2 = {0};
    LOS_MEM_POOL_STATUS st3 = {0};
    LOS_MEM_POOL_STATUS st4 = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxB1, idxS1, idxS2, idxS3;

    ret = TraceScnSessionBegin(TRACE_MEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MemInit(g_tracePool, sizeof(g_tracePool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemInfoGet(g_tracePool, &st1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    q = LOS_MemAlloc(g_tracePool, 256);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)q, (UINTPTR)NULL, 0, EXIT);
    LOS_TRACE(MEM_INFO_REQ, g_tracePool);
    ret = LOS_MemInfoGet(g_tracePool, &st2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MemFree(g_tracePool, q);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    q = NULL;
    LOS_TRACE(MEM_INFO_REQ, g_tracePool);
    ret = LOS_MemInfoGet(g_tracePool, &st3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    leak = LOS_MemAlloc(g_tracePool, 256);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)leak, (UINTPTR)NULL, 0, EXIT);
    LOS_TRACE(MEM_INFO_REQ, g_tracePool);
    ret = LOS_MemInfoGet(g_tracePool, &st4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxB1 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool, 0);
    idxS1 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool, 1);
    idxS2 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool, 2);
    idxS3 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool, 3);
    ICUNIT_GOTO_NOT_EQUAL(idxB1, -1, idxB1, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxS1, -1, idxS1, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxS2, -1, idxS2, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxS3, -1, idxS3, EXIT);

    ICUNIT_GOTO_EQUAL(frames[idxB1].params[0], st1.totalUsedSize, frames[idxB1].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxB1].params[1], st1.totalFreeSize, frames[idxB1].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS1].params[0], st2.totalUsedSize, frames[idxS1].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS1].params[1], st2.totalFreeSize, frames[idxS1].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[0], st3.totalUsedSize, frames[idxS2].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[1], st3.totalFreeSize, frames[idxS2].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS3].params[0], st4.totalUsedSize, frames[idxS3].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS3].params[1], st4.totalFreeSize, frames[idxS3].params[1], EXIT);

    ICUNIT_GOTO_EQUAL(frames[idxS1].params[0] - frames[idxB1].params[0] >= 256, TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[0], frames[idxB1].params[0], frames[idxS2].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS3].params[0] > frames[idxB1].params[0], TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxB1].params[0] + frames[idxB1].params[1],
                      frames[idxS1].params[0] + frames[idxS1].params[1], 0, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS1].params[0] + frames[idxS1].params[1],
                      frames[idxS2].params[0] + frames[idxS2].params[1], 0, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[0] + frames[idxS2].params[1],
                      frames[idxS3].params[0] + frames[idxS3].params[1], 0, EXIT);

EXIT:
    (VOID)LOS_MemFree(g_tracePool, q);
    (VOID)LOS_MemFree(g_tracePool, leak);
    (VOID)LOS_MemDeInit(g_tracePool);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace026(VOID)
{
    TEST_ADD_CASE("ItLosTrace026", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
