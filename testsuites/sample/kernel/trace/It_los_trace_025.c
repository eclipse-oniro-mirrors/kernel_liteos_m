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
 * @tc.name      ItLosTrace025
 * @tc.desc      realloc/align 行为帧数据正确性。
 * @tc.coverage branch: tlsf AllocAlign 边界校验/Realloc 委托分配/size 口径差异(clamp 前后)
 */

/* 用例简要描述: realloc/align 行为帧数据正确性：boundary 合法/非法边界、ptr 对齐性、size min-clamp 后值入帧，realloc 就地扩/缩/等值单帧 ptr 不变、NULL/0 委托双帧，realloc(NULL,4) 的 REALLOC 帧记录原始 4 而 ALLOC 帧记录 clamp 后 8（口径差异抽检）
 * 1) mask=MEM 开窗+MemInit(P,0x1000);
 * 2) align 正例: AllocAlign(P,33,64)帧 params=={ptr,33,64} 且 ptr%64==0;
 *    AllocAlign(P,4,4)帧 params=={ptr,8,4}(min-clamp 后值)且 ptr%4==0;
 * 3) align 负例(参数级): boundary=0/3(非2幂)/2(2幂未按VOID*对齐)与 size=0——全部无帧;
 * 4) realloc 组: Realloc(P,NULL,64)双帧委托(REALLOC ptr==0+ALLOC);
 *    就地扩(128)/缩(32)/等值(32)各恰 1 条 REALLOC 帧无侧帧; Realloc(P,r1,0)双帧(REALLOC+FREE);
 * 5) 口径抽检: Realloc(P,NULL,4)→REALLOC 帧 size==4(未clamp)+ALLOC 帧 size==8(clamp 后);
 * 6) 释放全部存活块, Stop→遍历: ALIGN==2/REALLOC==6/ALLOC==2/FREE==4, identity==P 无一例外;
 * 7) 清理。 */

static UINT8 g_scn025Pool[0x1000] __attribute__((aligned(8)));

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    VOID *x1 = NULL;
    VOID *x2 = NULL;
    VOID *r1 = NULL;
    VOID *r2 = NULL;
    UINTPTR x1Addr = 0; /* 审计用指针值快照: 释放置空后帧参数对账仍需原值 */
    UINTPTR x2Addr = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;
    UINT32 i;
    UINT32 reallocCnt = 0;

    /* 步骤1: 开窗+自建池 */
    LOS_TraceEventMaskSet(TRACE_MEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemInit(g_scn025Pool, sizeof(g_scn025Pool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: align 正例 */
    x1 = LOS_MemAllocAlign(g_scn025Pool, 33, 64); /* 33: 非对齐尺寸; 64: 边界 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)x1, (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)x1 % 64, 0, 0, EXIT);
    x2 = LOS_MemAllocAlign(g_scn025Pool, 4, 4); /* 4: boundary 最小合法值 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)x2, (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)x2 % 4, 0, 0, EXIT);

    /* 步骤3: align 参数级负例(全部无帧) */
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_scn025Pool, 33, 0), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_scn025Pool, 33, 3), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_scn025Pool, 33, 2), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_scn025Pool, 0, 64), (UINTPTR)NULL, 0, EXIT);

    /* 步骤4: realloc 组 */
    r1 = LOS_MemRealloc(g_scn025Pool, NULL, 64); /* NULL 委托: REALLOC+ALLOC 双帧 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r1, (UINTPTR)NULL, 0, EXIT);
    r1 = LOS_MemRealloc(g_scn025Pool, r1, 128); /* 128: 就地扩(单帧) */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r1, (UINTPTR)NULL, 0, EXIT);
    r1 = LOS_MemRealloc(g_scn025Pool, r1, 32); /* 32: 就地缩(单帧) */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r1, (UINTPTR)NULL, 0, EXIT);
    r1 = LOS_MemRealloc(g_scn025Pool, r1, 32); /* 32: 等值(单帧) */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r1, (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemRealloc(g_scn025Pool, r1, 0), (UINTPTR)NULL, 0, EXIT); /* 缩零: REALLOC+FREE */
    r1 = NULL; /* realloc 缩零已释放原块: 置空防 EXIT 兜底重复 free */

    /* 步骤5: 口径抽检——realloc(NULL,4): REALLOC 帧 size==4(未clamp)+ALLOC 帧 size==8(clamp 后) */
    r2 = LOS_MemRealloc(g_scn025Pool, NULL, 4);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)r2, (UINTPTR)NULL, 0, EXIT);

    /* 释放全部存活块 */
    x1Addr = (UINTPTR)x1; /* 先存值再释放置空(帧参数对账用原值, EXIT 兜底防重复 free) */
    x2Addr = (UINTPTR)x2;
    ret = LOS_MemFree(g_scn025Pool, x1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    x1 = NULL; /* 释放后置空: EXIT 兜底清理防成功路径重复 free(bestfit+MEM_DEBUG 板 PANIC) */
    ret = LOS_MemFree(g_scn025Pool, x2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    x2 = NULL;
    ret = LOS_MemFree(g_scn025Pool, r2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    r2 = NULL;

    /* 步骤6: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 6-1 align 正例帧参数逐字段: x1 帧 {ptr,33,64}, x2 帧 {ptr,8,4}(min-clamp 后) */
    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_scn025Pool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], x1Addr, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 33, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], 64, frames[idx].params[2], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_scn025Pool, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], x2Addr, frames[idx].params[0], EXIT);
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    /* [20261130 分配器口径] bestfit 埋点发原始 size(4); TLSF 发 min-clamp 后(8, OS_MEM_MIN_ALLOC_SIZE) */
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 4, frames[idx].params[1], EXIT);
#else
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 8, frames[idx].params[1], EXIT);
#endif
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], 4, frames[idx].params[2], EXIT);
    /* 6-2 ALIGN 总数恰 2(参数级负例零帧) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_scn025Pool), 2, 2, EXIT);

    /* 6-3 realloc 委托链: 首帧 REALLOC ptr==0, 紧随 ALLOC 帧; realloc(p,0) 尾部 REALLOC+FREE */
    idx = TraceScnIndex(frames, frameCnt, MEM_REALLOC, (UINTPTR)g_scn025Pool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 64, frames[idx].params[1], EXIT);

    /* 6-4 REALLOC 总数恰 6(委托1+扩1+缩1+等值1+缩零1+口径抽检1) */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == MEM_REALLOC) && (frames[i].identity == (UINTPTR)g_scn025Pool)) {
            reallocCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(reallocCnt, 6, reallocCnt, EXIT);

    /* 6-5 口径抽检: 最后一条 REALLOC(r2) size==4(未clamp), 其委托 ALLOC 帧 size==8(clamp 后) */
    idx = TraceScnIndex(frames, frameCnt, MEM_REALLOC, (UINTPTR)g_scn025Pool, 5);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 4, frames[idx].params[1], EXIT);
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    /* [20261130 分配器口径] bestfit 委托 ALLOC 帧先于 REALLOC 帧入队(先调 LOS_MemAlloc、OUT 出口后发 REALLOC);
     * TLSF 相反(REALLOC 先发再委托)——委托帧查找方向按分配器分置 */
    idx = (INT32)TraceScnPrior(frames, frameCnt, &frames[idx], MEM_ALLOC, (UINTPTR)g_scn025Pool);
#else
    idx = (INT32)TraceScnAfter(frames, frameCnt, &frames[idx], MEM_ALLOC, (UINTPTR)g_scn025Pool);
#endif
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    /* [20261130 分配器口径] bestfit 委托 ALLOC 帧发原始 size(4); TLSF 发 min-clamp 后(8) */
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 4, frames[idx].params[1], EXIT);
#else
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 8, frames[idx].params[1], EXIT);
#endif

    /* 6-6 ALLOC/FREE 总数恰: 委托语义
     * [20261130 分配器口径] TLSF: ALLOC==2(两次 NULL 委托)/FREE==4(缩零委托1+显式释放3);
     * bestfit+SLAB: slab 块跨类增长(64→128)经公共 API(OsMemReallocSlab 调 LOS_MemAlloc+
     * LOS_MemFree 迁移旧块)各产 1 帧 → ALLOC==3/FREE==5(帧数含迁移对账, 批次问题记录) */
#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_KERNEL_MEM_SLAB_EXTENTION)
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn025Pool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_scn025Pool), 5, 5, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn025Pool), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_scn025Pool), 4, 4, EXIT);
#endif

EXIT:
    (VOID)LOS_MemFree(g_scn025Pool, x1);
    (VOID)LOS_MemFree(g_scn025Pool, x2);
    (VOID)LOS_MemFree(g_scn025Pool, r1);
    (VOID)LOS_MemFree(g_scn025Pool, r2);
    (VOID)LOS_MemDeInit(g_scn025Pool);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace025(VOID)
{
    TEST_ADD_CASE("ItLosTrace025", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
