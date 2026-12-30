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
    VOID *p1 = NULL;
    VOID *p2 = NULL;
    VOID *p3 = NULL;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxBase, idxS1, idxS2;

    ret = TraceScnSessionBegin(TRACE_MEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MemInit(g_tracePool, sizeof(g_tracePool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    p1 = LOS_MemAlloc(g_tracePool, 256) ;
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)p1, (UINTPTR)NULL, 0, EXIT);
    p2 = LOS_MemAlloc(g_tracePool, 256) ;
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)p2, (UINTPTR)NULL, 0, EXIT);
    p3 = LOS_MemAlloc(g_tracePool, 256) ;
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)p3, (UINTPTR)NULL, 0, EXIT);
    ret = LOS_MemFree(g_tracePool, p1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p1 = NULL;
    ret = LOS_MemFree(g_tracePool, p2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p2 = NULL;

    LOS_TRACE(MEM_INFO_REQ, g_tracePool);

    ret = LOS_MemFree(g_tracePool, p3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p3 = NULL;
    LOS_TRACE(MEM_INFO_REQ, g_tracePool);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_tracePool), 3, 3, EXIT);

    idxBase = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxBase, -1, idxBase, EXIT);
    idxS1 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool, 1);
    ICUNIT_GOTO_NOT_EQUAL(idxS1, -1, idxS1, EXIT);
    idxS2 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool, 2);
    ICUNIT_GOTO_NOT_EQUAL(idxS2, -1, idxS2, EXIT);

    ICUNIT_GOTO_EQUAL(frames[idxS1].params[0] > frames[idxBase].params[0], TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[0], frames[idxBase].params[0], frames[idxS2].params[0], EXIT);

EXIT:
    (VOID)LOS_MemFree(g_tracePool, p1);
    (VOID)LOS_MemFree(g_tracePool, p2);
    (VOID)LOS_MemFree(g_tracePool, p3);
    (VOID)LOS_MemDeInit(g_tracePool);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace024(VOID)
{
    TEST_ADD_CASE("ItLosTrace024", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
