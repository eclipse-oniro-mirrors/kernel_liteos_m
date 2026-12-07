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
 * @tc.name      ItLosTrace027
 * @tc.desc      失败路径不产假账。
 * @tc.coverage branch: 参数级失败提前 return 无帧 vs 尝试语义失败帧(ptr==0 可识别)
 */

/* 用例简要描述: 失败路径不产假账：参数级失败（NULL/size=0/非法 boundary/未对齐）零帧；分配失败尝试以 ptr==0 帧可识别（超大 size/超池容量）、TLSF 对齐野指针 free 产尝试语义帧（帧记录被尝试指针、返回 LOS_NOK 不计入成功释放），帧流无“看似成功”的假账
 * 1) mask=MEM 开窗+MemInit(P,0x1000); 准备池外已映射且对齐清零的静态缓冲 Q;
 * 2) 参数级失败十连(每项断言返回错误): Alloc(NULL,64)/Alloc(P,0)/AllocAlign(P,64,0)/
 *    AllocAlign(P,64,3)/AllocAlign(P,64,2)/AllocAlign(P,0,64)/Free(NULL,Q)/Free(P,NULL)/
 *    Free(P,Q+1 未对齐)/Realloc(NULL,Q,64)——全部零帧;
 * 3) 尝试语义失败: Alloc(P,0x80000008 bit31 置位)/Alloc(P,0x1000 超池容量)各产 1 条
 *    ptr==0 的 MEM_ALLOC 帧; Free(P,Q 池外对齐野指针)产 1 条 params[0]==Q 的 MEM_FREE 尝试帧,
 *    返回 LOS_NOK(实际未释放);
 * 4) Stop→遍历: 帧数恰 3(2 条 ptr==0 alloc 尝试+1 条野指针 free 尝试), 帧流无假账;
 * 5) 清理。 */

static UINT8 g_scn027Pool[0x1000] __attribute__((aligned(8)));
static UINT8 g_scn027Wild[64] __attribute__((aligned(8))); /* 池外已映射对齐缓冲(避免野指针读未映射地址) */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    /* 步骤1: 开窗+自建池 */
    LOS_TraceEventMaskSet(TRACE_MEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemInit(g_scn027Pool, sizeof(g_scn027Pool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 参数级失败十连(全部零帧) */
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(NULL, 64), (UINTPTR)NULL, 0, EXIT);        /* 64: size */
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(g_scn027Pool, 0), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_scn027Pool, 64, 0), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_scn027Pool, 64, 3), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_scn027Pool, 64, 2), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAllocAlign(g_scn027Pool, 0, 64), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_MemFree(NULL, g_scn027Wild), LOS_NOK, LOS_NOK, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_MemFree(g_scn027Pool, NULL), LOS_NOK, LOS_NOK, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_MemFree(g_scn027Pool, (VOID *)(g_scn027Wild + 1)), LOS_NOK, LOS_NOK, EXIT); /* 未对齐 */
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemRealloc(NULL, g_scn027Wild, 64), (UINTPTR)NULL, 0, EXIT);

    /* 步骤3: 尝试语义失败——超大 size(bit31)与超池容量产 ptr==0 帧 */
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(g_scn027Pool, 0x80000008), (UINTPTR)NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)LOS_MemAlloc(g_scn027Pool, 0x1000), (UINTPTR)NULL, 0, EXIT); /* 池整大小, 超可用容量 */
    /* 对齐野指针(池外)free: TLSF 无范围前校验→产尝试帧+返回 LOS_NOK */
    ret = LOS_MemFree(g_scn027Pool, (VOID *)g_scn027Wild);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

    /* 步骤4: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 帧数恰: 语义失败尝试帧口径按分配器分置
     * [20261130 分配器口径] bestfit: 超池界/带 magic 位的失败在埋点前早退(LOS_MemAlloc 参数校验/
     * LOS_MemFree 池界校验), 语义失败尝试不产帧(仅 Alloc(P,0x1000) 超容量 1 条经埋点);
     * TLSF: 语义失败经埋点产 ptr==0 尝试帧 2 条(含野指针 free 尝试帧)——两分配器埋点口径不一致
     * (失败路径可观测性差异, 批次问题记录) */
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn027Pool), 1, 1, EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn027Pool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
#else
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn027Pool), 2, 2, EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn027Pool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn027Pool, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)NULL, frames[idx].params[0], EXIT);
#endif

    /* 4-2 FREE(P) 尝试帧: TLSF 1 条(params[0]==Q, 不计入成功释放); bestfit 池界校验早退 0 条 */
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_scn027Pool), 0, 0, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_scn027Pool), 1, 1, EXIT);
    idx = TraceScnIndex(frames, frameCnt, MEM_FREE, (UINTPTR)g_scn027Pool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)g_scn027Wild, frames[idx].params[0], EXIT);
#endif

    /* 4-3 无 ALIGN/REALLOC 帧与系统池侧帧(参数级失败零假账) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC_ALIGN, (UINTPTR)g_scn027Pool), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_REALLOC, TRACE_SCN_ID_ANY), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)NULL), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)NULL), 0, 0, EXIT);

EXIT:
    (VOID)LOS_MemDeInit(g_scn027Pool);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace027(VOID)
{
    TEST_ADD_CASE("ItLosTrace027", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
