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


static UINT8 g_scn027Wild[64] __attribute__((aligned(8)));

/* Summary: TraceStop/TraceRecordGet; expects OK/(UINTPTR)NULL/LOS_NOK/..., LOS_MemFree(g_tracePool=(VOI. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    ret = TraceScnSessionBegin(TRACE_MEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemInit(g_tracePool, sizeof(g_tracePool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(NULL, 64), (UINTPTR)NULL, 0, EXIT);        /* 64: size */
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(g_tracePool, 0), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_tracePool, 64, 0), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_tracePool, 64, 3), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_tracePool, 64, 2), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_tracePool, 0, 64), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_MemFree(NULL, g_scn027Wild), LOS_NOK, LOS_NOK, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_MemFree(g_tracePool, NULL), LOS_NOK, LOS_NOK, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_MemFree(g_tracePool, (VOID *)(g_scn027Wild + 1)), LOS_NOK, LOS_NOK, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemRealloc(NULL, g_scn027Wild, 64), (UINTPTR)NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(g_tracePool, 0x80000008), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(g_tracePool, 0x1000), (UINTPTR)NULL, 0, EXIT);
    ret = LOS_MemFree(g_tracePool, (VOID *)g_scn027Wild);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool), 1, 1, EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
#else
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool), 2, 2, EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
#endif

#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_tracePool), 0, 0, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_tracePool), 1, 1, EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_FREE, (UINTPTR)g_tracePool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)g_scn027Wild, frames[idx].params[0], EXIT);
#endif

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_tracePool), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_REALLOC, TRACE_SCN_ID_ANY), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)NULL), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)NULL), 0, 0, EXIT);

EXIT:
    (VOID)LOS_MemDeInit(g_tracePool);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace027(VOID)
{
    TEST_ADD_CASE("ItLosTrace027", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
