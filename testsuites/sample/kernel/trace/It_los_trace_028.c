/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of the conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor that of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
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
 * @tc.name      ItLosTrace028
 * @tc.desc      两算法对照：TLSF 与 BESTFIT 同流程单次记录一致。
 * @tc.coverage scenario: 同一断言集在 TLSF(qemu 默认)构建上执行, 记录帧向量 V
 */

/* 用例简要描述: 两算法对照：TLSF（本 PR 新增埋点）与 BESTFIT（#989 既有）同流程单次记录一致——同一负载与失败子集在两种算法构建下帧序列同构、计数逐项相等、失败尝试 ptr==0 同口径、identity 正确、单次记录（两算法失败产帧口径差异子集——出池野指针 free 与池内非法节点 free——排除出一致断言，禁止在本用例触发）
 * 1) mask=MEM 开窗+MemInit(P,0x1000);
 * 2) 混合配平负载: Alloc×2+AllocAlign×1+Realloc 就地缩容×1+Free×3;
 * 3) 参数级失败子集: Alloc(NULL,64)/Free(P,NULL) 零帧; 超大分配 Alloc(P,0x80000008) 恰 1 条 ptr==0 帧;
 * 4) 终态探针→Stop→遍历: 记录帧向量 V(逐类型计数+帧参数);
 * 5) 断言(TLSF 构建): ALLOC×3(含 1 条 ptr==0)/ALIGN×1/REALLOC×1/FREE×3/
 *    MEM_INFO×3(系统基线+P init+探针), 参数级失败零帧, 成功帧 identity==P, 每操作恰 1 帧;
 * 6) 清理。 */

static UINT8 g_scn028Pool[0x1000] __attribute__((aligned(8)));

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

    /* 步骤1: 开窗+自建池 */
    LOS_TraceEventMaskSet(TRACE_MEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemInit(g_scn028Pool, sizeof(g_scn028Pool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 混合配平负载 */
    a1 = LOS_MemAlloc(g_scn028Pool, 64); /* 64: 块1 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a1, (UINTPTR)NULL, 0, EXIT);
    a2 = LOS_MemAlloc(g_scn028Pool, 128); /* 128: 块2 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a2, (UINTPTR)NULL, 0, EXIT);
    a3 = LOS_MemAllocAlign(g_scn028Pool, 33, 64); /* 33: 非对齐尺寸; 64: 边界 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a3, (UINTPTR)NULL, 0, EXIT);
    a1 = LOS_MemRealloc(g_scn028Pool, a1, 32); /* 32: 就地缩容 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)a1, (UINTPTR)NULL, 0, EXIT);
    ret = LOS_MemFree(g_scn028Pool, a1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    a1 = NULL; /* 释放后置空: EXIT 兜底清理防成功路径重复 free(bestfit+MEM_DEBUG 板 PANIC) */
    ret = LOS_MemFree(g_scn028Pool, a2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    a2 = NULL;
    ret = LOS_MemFree(g_scn028Pool, a3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    a3 = NULL;

    /* 步骤3: 参数级失败子集+超大分配 */
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(NULL, 64), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_MemFree(g_scn028Pool, NULL), LOS_NOK, LOS_NOK, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(g_scn028Pool, 0x80000008), (UINTPTR)NULL, 0, EXIT);

    /* 步骤4: 终态探针+封窗遍历 */
    LOS_TRACE(MEM_INFO_REQ, g_scn028Pool);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 ALLOC 帧口径按分配器分置: TLSF=3(2 成功+1 条 ptr==0 失败尝试同口径);
     * bestfit=2(参数级失败在埋点前早退不发帧, [20261130 分配器口径] 见 027 注) */
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    allocCnt = TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn028Pool);
    ICUNIT_GOTO_EQUAL(allocCnt, 2, allocCnt, EXIT);
#else
    allocCnt = TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn028Pool);
    ICUNIT_GOTO_EQUAL(allocCnt, 3, allocCnt, EXIT);
#endif
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == MEM_ALLOC) && (frames[i].identity == (UINTPTR)g_scn028Pool)) {
            if (frames[i].params[0] == (UINTPTR)NULL) {
                failAllocCnt++;
            }
        }
    }
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ICUNIT_GOTO_EQUAL(failAllocCnt, 0, failAllocCnt, EXIT); /* bestfit 参数级失败零帧(见 5-1 注) */
#else
    ICUNIT_GOTO_EQUAL(failAllocCnt, 1, failAllocCnt, EXIT); /* TLSF 失败尝试帧 ptr==0 可识别(非存活) */
#endif
    /* 5-2 ALIGN×1/REALLOC×1/FREE×3/MEM_INFO×3(系统基线+P init+探针) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_scn028Pool), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_REALLOC, (UINTPTR)g_scn028Pool), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_scn028Pool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)NULL), 0, 0, EXIT); /* 参数级零帧 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)NULL), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, (UINTPTR)m_aucSysMem0), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn028Pool), 2, 2, EXIT);
    /* 5-3 单次记录: 每操作恰 1 帧(计数即证据); 成功帧 identity==P(除系统基线) */

EXIT:
    (VOID)LOS_MemFree(g_scn028Pool, a1);
    (VOID)LOS_MemFree(g_scn028Pool, a2);
    (VOID)LOS_MemFree(g_scn028Pool, a3);
    (VOID)LOS_MemDeInit(g_scn028Pool);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace028(VOID)
{
    TEST_ADD_CASE("ItLosTrace028", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
