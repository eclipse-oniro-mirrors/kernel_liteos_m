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
 * @tc.name      ItLosTrace026
 * @tc.desc      水位对账：基线-终态水位差与帧对账。
 * @tc.coverage scenario: MEM_INFO 帧 params 与 LOS_MemInfoGet 同刻实测逐字段一致
 */

/* 用例简要描述: 水位对账：基线-终态水位差与帧对账——MEM_INFO 帧 params 与用例同刻 LOS_MemInfoGet 实测逐字段相等、used+free 池内不变量、配平终态回落基线、泄漏态水位可定位
 * 1) mask=MEM 开窗;
 * 2) MemInit(P,0x1000) 后立即 LOS_MemInfoGet 实测 st1→基线帧 b1, 断言 b1.params==st1 逐字段;
 * 3) Alloc(P,256)后采样 s1+实测 st2: s1==st2 逐字段, s1.used−b1.used≥256(节点开销方向);
 *   [20261130 板级适配] 尺寸 96/64→256: SLAB_EXTENTION 板(hi3322/ws63)≤128B 小对象由池初始化预建
 *   slab 类供给, MEM_INFO 水位不随分配变化; >128B 走常规 bestfit 路径, TLSF/bestfit 口径一致
 * 4) Free 后采样 s2+实测 st3: s2==st3, s2.used==b1.used(配平回落);
 * 5) 再 Alloc(P,256) 保留(泄漏态)采样 s3+实测 st4: s3==st4, s3.used>b1.used(泄漏可定位);
 * 6) Stop→遍历: 四帧 used+free 两两相等(池容量不变量), identity 均==P;
 * 7) 清理(释放残留块+DeInit)。 */

static UINT8 g_scn026Pool[0x1000] __attribute__((aligned(8)));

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

    /* 步骤1: 开窗 */
    LOS_TraceEventMaskSet(TRACE_MEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 基线帧 b1 与同刻实测对账 */
    ret = LOS_MemInit(g_scn026Pool, sizeof(g_scn026Pool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemInfoGet(g_scn026Pool, &st1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: Alloc(P,256)→采样 s1+实测 st2 */
    q = LOS_MemAlloc(g_scn026Pool, 256); /* 256: [20261130 板级适配] >128 绕开 SLAB 类(hi3322/ws63 水位口径), 泄漏定位基准块 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)q, (UINTPTR)NULL, 0, EXIT);
    LOS_TRACE(MEM_INFO_REQ, g_scn026Pool);
    ret = LOS_MemInfoGet(g_scn026Pool, &st2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: Free(q)→采样 s2+实测 st3 */
    ret = LOS_MemFree(g_scn026Pool, q);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    q = NULL; /* 释放后置空: EXIT 兜底清理防成功路径重复 free(bestfit+MEM_DEBUG 板 PANIC) */
    LOS_TRACE(MEM_INFO_REQ, g_scn026Pool);
    ret = LOS_MemInfoGet(g_scn026Pool, &st3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤5: Alloc(P,256) 保留泄漏态→采样 s3+实测 st4 */
    leak = LOS_MemAlloc(g_scn026Pool, 256); /* 256: [20261130 板级适配] >128 绕开 SLAB 类, 保留不释放 */
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)leak, (UINTPTR)NULL, 0, EXIT);
    LOS_TRACE(MEM_INFO_REQ, g_scn026Pool);
    ret = LOS_MemInfoGet(g_scn026Pool, &st4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤6: Stop 后遍历对账 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxB1 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn026Pool, 0);
    idxS1 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn026Pool, 1);
    idxS2 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn026Pool, 2);
    idxS3 = TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn026Pool, 3);
    ICUNIT_GOTO_NOT_EQUAL(idxB1, -1, idxB1, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxS1, -1, idxS1, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxS2, -1, idxS2, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxS3, -1, idxS3, EXIT);

    /* 6-1 帧值==同刻实测(逐字段) */
    ICUNIT_GOTO_EQUAL(frames[idxB1].params[0], st1.totalUsedSize, frames[idxB1].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxB1].params[1], st1.totalFreeSize, frames[idxB1].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS1].params[0], st2.totalUsedSize, frames[idxS1].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS1].params[1], st2.totalFreeSize, frames[idxS1].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[0], st3.totalUsedSize, frames[idxS2].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[1], st3.totalFreeSize, frames[idxS2].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS3].params[0], st4.totalUsedSize, frames[idxS3].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS3].params[1], st4.totalFreeSize, frames[idxS3].params[1], EXIT);

    /* 6-2 水位差方向: s1.used−b1.used ≥ 256(节点开销方向) */
    ICUNIT_GOTO_EQUAL(frames[idxS1].params[0] - frames[idxB1].params[0] >= 256, TRUE, 0, EXIT);
    /* 6-3 配平回落: s2.used == b1.used */
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[0], frames[idxB1].params[0], frames[idxS2].params[0], EXIT);
    /* 6-4 泄漏态可定位: s3.used > b1.used */
    ICUNIT_GOTO_EQUAL(frames[idxS3].params[0] > frames[idxB1].params[0], TRUE, 0, EXIT);
    /* 6-5 池容量不变量: 四帧 used+free 两两相等 */
    ICUNIT_GOTO_EQUAL(frames[idxB1].params[0] + frames[idxB1].params[1],
                      frames[idxS1].params[0] + frames[idxS1].params[1], 0, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS1].params[0] + frames[idxS1].params[1],
                      frames[idxS2].params[0] + frames[idxS2].params[1], 0, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxS2].params[0] + frames[idxS2].params[1],
                      frames[idxS3].params[0] + frames[idxS3].params[1], 0, EXIT);

EXIT:
    (VOID)LOS_MemFree(g_scn026Pool, q);
    (VOID)LOS_MemFree(g_scn026Pool, leak);
    (VOID)LOS_MemDeInit(g_scn026Pool);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace026(VOID)
{
    TEST_ADD_CASE("ItLosTrace026", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
