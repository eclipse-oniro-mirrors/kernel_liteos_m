/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

/*
 * @tc.name      ItLosTrace023
 * @tc.desc      完整审计会话旅程与基线帧。
 * @tc.coverage branch: LOS_TraceStart MEM_INFO_REQ 基线/幂等、OsTraceHook 换型 MEM_INFO、单次记录
 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    VOID *a1 = NULL;
    VOID *a2 = NULL;
    VOID *a3 = NULL;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;
    INT32 idxBase;

    /* 步骤1: MEM 掩码开窗——系统池基线帧恰 1 条+幂等 start 不重发 */
    ret = TraceScnSessionBegin(TRACE_MEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TraceStart(); /* 幂等(STARTED 分支直接返回) */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 自建池 init 基线帧 */
    ret = LOS_MemInit(g_tracePool, sizeof(g_tracePool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 混合负载(单次记录) */
    a1 = LOS_MemAlloc(g_tracePool, 64);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a1, (UINTPTR)NULL, 0, EXIT);
    a2 = LOS_MemAlloc(g_tracePool, 128);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a2, (UINTPTR)NULL, 0, EXIT);
    a3 = LOS_MemAllocAlign(g_tracePool, 33, 64); /* 33: 非对齐尺寸; 64: 边界 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a3, (UINTPTR)NULL, 0, EXIT);
    a1 = LOS_MemRealloc(g_tracePool, a1, 32); /* 32: 就地缩容(单帧) */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a1, (UINTPTR)NULL, 0, EXIT);
    ret = LOS_MemFree(g_tracePool, a2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemFree(g_tracePool, a3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemFree(g_tracePool, a1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 终态探针采样 */
    LOS_TRACE(MEM_INFO_REQ, g_tracePool);

    /* 步骤5: Stop 封窗遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 系统池基线恰 1 条, 幂等 start 未新增 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, (UINTPTR)m_aucSysMem0), 1, 1, EXIT);
    /* 5-2 P 的 init 基线恰 1 条 */
    idxBase = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxBase, -1, idxBase, EXIT);
    /* 5-3 负载帧恰: ALLOC×2/ALIGN×1/REALLOC×1/FREE×3, 全 identity==P, 无重复(单次记录) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_tracePool), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_REALLOC, (UINTPTR)g_tracePool), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_tracePool), 3, 3, EXIT);
    /* 5-4 换型核实: 帧流无 MEM_INFO_REQ(0x104); MEM_INFO 计数==3(1 系统+2 P) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO_REQ, TRACE_SCN_ID_ANY), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, TRACE_SCN_ID_ANY), 3, 3, EXIT);
    /* 5-5 探针帧: 第 2 条 identity==P 的 MEM_INFO, used 与 init 基线一致(配平回落) */
    idx = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_tracePool, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], frames[idxBase].params[0], frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], frames[idxBase].params[1], frames[idx].params[1], EXIT);
    /* 5-6 配对率: alloc 系成功帧 3(ALLOC×2+ALIGN×1, REALLOC 就地变换不计)==free 帧 3==100% */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_tracePool) +
                      TraceScnCount(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_tracePool),
                      TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_tracePool), 0, EXIT);

EXIT:
    (VOID)LOS_MemDeInit(g_tracePool);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace023(VOID)
{
    TEST_ADD_CASE("ItLosTrace023", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
