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
    VOID *x1 = NULL;
    VOID *x2 = NULL;
    VOID *r1 = NULL;
    VOID *r2 = NULL;
    UINTPTR x1Addr = 0;
    UINTPTR x2Addr = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;
    UINT32 i;
    UINT32 reallocCnt = 0;

    ret = TraceScnSessionBegin(TRACE_MEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemInit(g_tracePool, sizeof(g_tracePool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    x1 = LOS_MemAllocAlign(g_tracePool, 33, 64);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)x1, (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)x1 % 64, 0, 0, EXIT);
    x2 = LOS_MemAllocAlign(g_tracePool, 4, 4);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)x2, (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)x2 % 4, 0, 0, EXIT);

    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_tracePool, 33, 0), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_tracePool, 33, 3), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_tracePool, 33, 2), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_tracePool, 0, 64), (UINTPTR)NULL, 0, EXIT);

    r1 = LOS_MemRealloc(g_tracePool, NULL, 64);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r1, (UINTPTR)NULL, 0, EXIT);
    r1 = LOS_MemRealloc(g_tracePool, r1, 128);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r1, (UINTPTR)NULL, 0, EXIT);
    r1 = LOS_MemRealloc(g_tracePool, r1, 32);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r1, (UINTPTR)NULL, 0, EXIT);
    r1 = LOS_MemRealloc(g_tracePool, r1, 32);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r1, (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemRealloc(g_tracePool, r1, 0), (UINTPTR)NULL, 0, EXIT);
    r1 = NULL;

    r2 = LOS_MemRealloc(g_tracePool, NULL, 4);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r2, (UINTPTR)NULL, 0, EXIT);

    x1Addr = (UINTPTR)x1;
    x2Addr = (UINTPTR)x2;
    ret = LOS_MemFree(g_tracePool, x1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    x1 = NULL;
    ret = LOS_MemFree(g_tracePool, x2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    x2 = NULL;
    ret = LOS_MemFree(g_tracePool, r2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    r2 = NULL;

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_tracePool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], x1Addr, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 33, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], 64, frames[idx].params[2], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_tracePool, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], x2Addr, frames[idx].params[0], EXIT);
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 4, frames[idx].params[1], EXIT);
#else
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 8, frames[idx].params[1], EXIT);
#endif
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], 4, frames[idx].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_tracePool), 2, 2, EXIT);

    idx = TraceScnIndex(frames, frameCnt, MEM_REALLOC, (UINTPTR)g_tracePool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 64, frames[idx].params[1], EXIT);

    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == MEM_REALLOC) && (frames[i].identity == (UINTPTR)g_tracePool)) {
            reallocCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(reallocCnt, 6, reallocCnt, EXIT);

    idx = TraceScnIndex(frames, frameCnt, MEM_REALLOC, (UINTPTR)g_tracePool, 5);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 4, frames[idx].params[1], EXIT);
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    idx = (INT32)TraceScnPrior(frames, frameCnt, &frames[idx], MEM_ALLOC, (UINTPTR)g_tracePool);
#else
    idx = (INT32)TraceScnAfter(frames, frameCnt, &frames[idx], MEM_ALLOC, (UINTPTR)g_tracePool);
#endif
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 4, frames[idx].params[1], EXIT);
#else
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 8, frames[idx].params[1], EXIT);
#endif

#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_KERNEL_MEM_SLAB_EXTENTION)
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_tracePool), 5, 5, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_tracePool), 4, 4, EXIT);
#endif

EXIT:
    (VOID)LOS_MemFree(g_tracePool, x1);
    (VOID)LOS_MemFree(g_tracePool, x2);
    (VOID)LOS_MemFree(g_tracePool, r1);
    (VOID)LOS_MemFree(g_tracePool, r2);
    (VOID)LOS_MemDeInit(g_tracePool);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace025(VOID)
{
    TEST_ADD_CASE("ItLosTrace025", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
