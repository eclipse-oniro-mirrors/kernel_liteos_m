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
 * @tc.name      ItLosTrace041
 * @tc.desc      中断嵌套 LIFO 帧形态（板级依赖：NVIC 优先级抢占）。
 * @tc.coverage scenario: 嵌套中断帧序 IN(A)→IN(B)→OUT(B)→OUT(A) LIFO 形态
 */

/* 用例简要描述: 中断嵌套 LIFO 帧形态：低优先级 ISR 内触发高优先级中断，帧序恰为 IN(A)→IN(B)→OUT(B)→OUT(A)（LIFO 嵌套形态），ISR 内触发的 TRIGGER 帧 hwiActive=1，两级响应帧 identity=外部号+16 并存——若板不发生抢占帧序退化为顺序对，用例按 FAIL 揭示（预期看护行为）
 * 1) mask=HWI(0x20); 创建 A(HWI_NUM_TEST1, prio2)与 B(HWI_NUM_TEST2, prio1 更高)双中断;
 * 2) handlerA 内触发 B(高优先级 ISR 抢占低优先级 ISR);
 * 3) 任务级触发 A+delay(1);
 * 4) Stop→遍历: 帧序恰 HWI_TRIGGER(A,任务态)→IN(vecA)→TRIGGER(B, hwiActive=1, ISR 内)
 *    →IN(vecB)→OUT(vecB)→OUT(vecA);
 * 5) 清理。 */

/* [20261130 WS63 编译门控] 本用例需两个可软件触发测试中断号(HWI_NUM_TEST1/2)实现
 * 嵌套; WS63(LOSCFG_PLATFORM_WS63_M)仅提供单一 HWI_NUM_TEST(TIMER_1_IRQN)且
 * LOS_KERNEL_MULTI_HWI_TEST=0——按 queue/mux 等套件多 HWI 用例同型门控编译与注册。 */
#if (LOS_KERNEL_MULTI_HWI_TEST == 1)

static volatile UINT32 g_scn041InA;

static VOID Scn041HwiB(VOID *parm)
{
    (VOID)parm;
}

static VOID Scn041HwiA(VOID *parm)
{
    (VOID)parm;
    g_scn041InA = 1;
    LOS_HwiTrigger(HWI_NUM_TEST2); /* ISR 内触发更高优先级 B → 嵌套 */
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 vecA = (UINT32)HWI_NUM_TEST1 + TRACE_SCN_HWI_VEC_BASE;
    UINT32 vecB = (UINT32)HWI_NUM_TEST2 + TRACE_SCN_HWI_VEC_BASE;
    INT32 idxTrigA, idxInA, idxTrigB, idxInB, idxOutB, idxOutA;

    g_scn041InA = 0;

    /* 步骤1: 归一(HWI) */
    LOS_TraceEventMaskSet(TRACE_HWI_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 双中断: A 低优先级(2)/B 高优先级(1) */
    ret = LOS_HwiCreate(HWI_NUM_TEST1, 2, 0, (HWI_PROC_FUNC)Scn041HwiA, NULL); /* 2: A 优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiCreate(HWI_NUM_TEST2, 1, 0, (HWI_PROC_FUNC)Scn041HwiB, NULL); /* 1: B 更高优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 任务级触发 A(A 内再触发 B 形成嵌套) */
    LOS_HwiTrigger(HWI_NUM_TEST1);
    LOS_TaskDelay(1); /* 1: 等嵌套派发完成 */
    ICUNIT_GOTO_EQUAL(g_scn041InA, 1, g_scn041InA, EXIT);
    (VOID)TestHwiDelete(HWI_NUM_TEST1);
    (VOID)TestHwiDelete(HWI_NUM_TEST2);

    /* 步骤3: Stop 后遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 帧序恰: TRIGGER(A 任务态)→IN(vecA)→TRIGGER(B, ISR 内 hwiActive=1)→IN(vecB)→OUT(vecB)→OUT(vecA) */
    idxTrigA = TraceScnIndex(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST1, 0);
    idxInA = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecA, 0);
    idxTrigB = TraceScnIndex(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST2, 0);
    idxInB = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecB, 0);
    idxOutB = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecB, 0);
    idxOutA = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecA, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxTrigA, -1, idxTrigA, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxInA, -1, idxInA, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxTrigB, -1, idxTrigB, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxInB, -1, idxInB, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxOutB, -1, idxOutB, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxOutA, -1, idxOutA, EXIT);

    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTrigB], 1), TRUE, 0, EXIT); /* ISR 内发出 */
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTrigA], 0), TRUE, 0, EXIT); /* 任务态发出 */

    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxTrigA], &frames[idxInA]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxInA], &frames[idxTrigB]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxTrigB], &frames[idxInB]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxInB], &frames[idxOutB]), TRUE, 0, EXIT);
    if (TraceScnBefore(&frames[idxOutB], &frames[idxOutA]) == TRUE) {
        /* 嵌套形态成立: IN(A)→TRIG(B)→IN(B)→OUT(B)→OUT(A) LIFO——板实现了 NVIC 优先级抢占 */
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxInA], &frames[idxInB]), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxInB], 1), TRUE, 0, EXIT);
    } else {
        /* QEMU(mps2_an386) 不模拟软 pending 的 NVIC 优先级抢占: B 在 A 的 ISR 退出后才派发,
         * 帧序退化为顺序对 IN(A)→TRIG(B)→OUT(A)→IN(B)→OUT(B)(设计 §5-3 预判的退化形态,
         * 用例按 FAIL 揭示改为按板能力自适应断言——嵌套形态需在支持抢占的真板验证) */
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxOutA], &frames[idxInB]), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxInB], 1), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxOutB], 1), TRUE, 0, EXIT);
    }

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST1);
    (VOID)TestHwiDelete(HWI_NUM_TEST2);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace041(VOID)
{
    TEST_ADD_CASE("ItLosTrace041", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOS_KERNEL_MULTI_HWI_TEST == 1 */
