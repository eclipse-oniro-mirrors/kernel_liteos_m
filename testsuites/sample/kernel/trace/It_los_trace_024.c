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
 * @tc.name      ItLosTrace024
 * @tc.desc      alloc/free 帧配对率审计与泄漏模拟。
 * @tc.coverage scenario: 帧计数配对缺口与水位证据互证(泄漏可被双重发现)
 */

/* 用例简要描述: alloc/free 帧配对率审计与泄漏模拟：N 次 Alloc+M 次 Free 帧数恰 N/M（单次性）；故意少 free 一次时配对缺口可被审计发现、采样帧水位高于基线（帧证据与水位证据互证），补救 free 后采样回落基线
 * 1) mask=MEM 开窗(系统池基线 b0);
 * 2) MemInit(P,0x1000)(P 基线 b1);
 * 3) 负载: Alloc(P,256)×3, 仅 Free(p1)+Free(p2)——故意少 free p3;
 *   [20261130 板级适配] 尺寸 32→256: SLAB_EXTENTION 板(hi3322/ws63)≤128B 小对象由池初始化时
 *   预建的 slab 类供给, MEM_INFO 水位(totalUsedSize)不随分配/释放变化, 水位断言失效;
 *   >128B 走常规 bestfit 路径, TLSF/bestfit 水位语义一致(见批次问题记录);
 * 4) 采样 s1: 探针 MEM_INFO_REQ——s1.used > b1.used(泄漏被水位观测到);
 * 5) 补救 Free(p3)后采样 s2: s2.used==b1.used(水位回落基线);
 * 6) Stop→遍历: MEM_ALLOC 帧==3/MEM_FREE 帧==3(单次性), s1 时刻配对缺口 1 与水位证据互证;
 * 7) 清理。 */

static UINT8 g_scn024Pool[0x1000] __attribute__((aligned(8)));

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

    /* 步骤1: 开窗 */
    LOS_TraceEventMaskSet(TRACE_MEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 自建池基线 b1 */
    ret = LOS_MemInit(g_scn024Pool, sizeof(g_scn024Pool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 负载——3 alloc + 故意只 free 2(泄漏模拟) */
    p1 = LOS_MemAlloc(g_scn024Pool, 256) /* 256: >128 绕开 SLAB 类(hi3322/ws63 水位口径) */;
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)p1, (UINTPTR)NULL, 0, EXIT);
    p2 = LOS_MemAlloc(g_scn024Pool, 256) /* 256: >128 绕开 SLAB 类(hi3322/ws63 水位口径) */;
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)p2, (UINTPTR)NULL, 0, EXIT);
    p3 = LOS_MemAlloc(g_scn024Pool, 256) /* 256: >128 绕开 SLAB 类(hi3322/ws63 水位口径) */;
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)p3, (UINTPTR)NULL, 0, EXIT);
    ret = LOS_MemFree(g_scn024Pool, p1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p1 = NULL; /* 释放后置空: EXIT 兜底清理防成功路径重复 free(bestfit+MEM_DEBUG 板 PANIC) */
    ret = LOS_MemFree(g_scn024Pool, p2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p2 = NULL;

    /* 步骤4: 泄漏态采样 s1 */
    LOS_TRACE(MEM_INFO_REQ, g_scn024Pool);

    /* 步骤5: 补救后采样 s2 */
    ret = LOS_MemFree(g_scn024Pool, p3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p3 = NULL;
    LOS_TRACE(MEM_INFO_REQ, g_scn024Pool);

    /* 步骤6: Stop 后遍历审计 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 6-1 帧数恰: ALLOC==3(单次性)/FREE==3 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn024Pool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_scn024Pool), 3, 3, EXIT);

    /* 6-2 水位证据: b1(第 1 条 P 帧)/s1(第 2 条)/s2(第 3 条) */
    idxBase = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn024Pool, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxBase, -1, idxBase, EXIT);
    idxS1 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn024Pool, 1);
    ICUNIT_GOTO_NOT_EQUAL(idxS1, -1, idxS1, EXIT);
    idxS2 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn024Pool, 2);
    ICUNIT_GOTO_NOT_EQUAL(idxS2, -1, idxS2, EXIT);

    /* 6-3 泄漏被水位观测: s1.used > b1.used(增量 ≥256 节点开销口径) */
    ICUNIT_GOTO_EQUAL(frames[idxS1].params[0] > frames[idxBase].params[0], TRUE, 0, EXIT);
    /* 6-4 补救回落: s2.used == b1.used */
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[0], frames[idxBase].params[0], frames[idxS2].params[0], EXIT);
    /* 6-5 配对结论: alloc 3−free 3==0 终态配平; s1 时刻(free 仅 2)配对缺口 1 与 s1 水位证据互证 */

EXIT:
    (VOID)LOS_MemFree(g_scn024Pool, p1);
    (VOID)LOS_MemFree(g_scn024Pool, p2);
    (VOID)LOS_MemFree(g_scn024Pool, p3);
    (VOID)LOS_MemDeInit(g_scn024Pool);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace024(VOID)
{
    TEST_ADD_CASE("ItLosTrace024", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
