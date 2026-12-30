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
    VOID *a1 = NULL;
    VOID *a2 = NULL;
    VOID *a3 = NULL;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 i;
    UINT32 allocCnt = 0;
    UINT32 failAllocCnt = 0;

    ret = TraceScnSessionBegin(TRACE_MEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemInit(g_tracePool, sizeof(g_tracePool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    a1 = LOS_MemAlloc(g_tracePool, 64);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a1, (UINTPTR)NULL, 0, EXIT);
    a2 = LOS_MemAlloc(g_tracePool, 128);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a2, (UINTPTR)NULL, 0, EXIT);
    a3 = LOS_MemAllocAlign(g_tracePool, 33, 64);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a3, (UINTPTR)NULL, 0, EXIT);
    a1 = LOS_MemRealloc(g_tracePool, a1, 32);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a1, (UINTPTR)NULL, 0, EXIT);
    ret = LOS_MemFree(g_tracePool, a1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    a1 = NULL;
    ret = LOS_MemFree(g_tracePool, a2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    a2 = NULL;
    ret = LOS_MemFree(g_tracePool, a3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    a3 = NULL;

    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(NULL, 64), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_MemFree(g_tracePool, NULL), LOS_NOK, LOS_NOK, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(g_tracePool, 0x80000008), (UINTPTR)NULL, 0, EXIT);

    LOS_TRACE(MEM_INFO_REQ, g_tracePool);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    allocCnt = TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool);
    ICUNIT_GOTO_EQUAL(allocCnt, 2, allocCnt, EXIT);
#else
    allocCnt = TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool);
    ICUNIT_GOTO_EQUAL(allocCnt, 3, allocCnt, EXIT);
#endif
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == MEM_ALLOC) && (frames[i].identity == (UINTPTR)g_tracePool)) {
            if (frames[i].params[0] == (UINTPTR)NULL) {
                failAllocCnt++;
            }
        }
    }
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ICUNIT_GOTO_EQUAL(failAllocCnt, 0, failAllocCnt, EXIT);
#else
    ICUNIT_GOTO_EQUAL(failAllocCnt, 1, failAllocCnt, EXIT);
#endif
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_tracePool), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_REALLOC, (UINTPTR)g_tracePool), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_tracePool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)NULL), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)NULL), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, (UINTPTR)m_aucSysMem0), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool), 2, 2, EXIT);

EXIT:
    (VOID)LOS_MemFree(g_tracePool, a1);
    (VOID)LOS_MemFree(g_tracePool, a2);
    (VOID)LOS_MemFree(g_tracePool, a3);
    (VOID)LOS_MemDeInit(g_tracePool);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace028(VOID)
{
    TEST_ADD_CASE("ItLosTrace028", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
