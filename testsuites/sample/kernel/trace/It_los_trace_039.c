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

/*
 * 【BUG 隔离】KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE(见 bug_isolate.h):
 * 【现象】qemu 上 mask 0xA0 窗口被 SysTick 的 IN/OUT 帧(identity=15)灌满并环绕,
 *   SWtmr 全链叙事帧被挤出, 6-1~6-5 断言全数失真(实测 dump: 40+ tick 帧/窗)。
 * 【根因】los_trace.c OsTraceHwiFilter 的 OS_TICK_INT_NUM 在该 TU 解析为
 *   los_config.h 兜底 0xff, 板级真实值 15(asm/interrupt_config.h)未被包含链触达。
 * 【修复方向】tick(15) 的 IN/OUT 帧按默认名单契约被滤除。
 * 【恢复方法】修复合入后 bug_isolate.h 宏置 1, 本用例恢复注册常跑。
 * 【关联】批次问题记录 20261126_0001。
 */
#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

/*
 * @tc.name      ItLosTrace039
 * @tc.desc      mask 0xA0 端到端时序审计旅程（HWI|SWTMR）。
 * @tc.coverage scenario: 中断与定时器全链帧序 CREATE→START→TRIG→IN/OUT→EXPIRED→STOP→DELETE
 */

/* 用例简要描述: mask 0xA0(HWI|SWTMR) 一次窗口放开的端到端时序审计旅程：注册中断+周期定时器→软触发+到期负载→stop→dump 帧遍历，全链帧序可重建、每次物理中断恰 1 对 IN/OUT（去重）、tick/UART 默认过滤零噪声帧
 * 1) mask=0xA0→Stop→Reset→Start;
 * 2) 创建周期定时器(interval=4)并 Start;
 * 3) 创建并使能测试中断(HWI_NUM_TEST, prio2);
 * 4) 软触发中断×2(间隔 delay(1)); delay(2*4+2) 到期窗 N=2;
 * 5) Stop 定时器→静默窗→Delete 定时器→TestHwiDelete;
 * 6) Stop→dump→遍历: SWTMR CREATE/START/STOP/DELETE 各恰 1, START params=(mode, interval);
 *    EXPIRED 恰 N 条且 STOP 帧后 0 条; HWI CREATE(+SHARE)/ENABLE 各恰 1(外部号);
 *    TRIGGER 恰 2(外部号, hwiActive=0); IN/OUT 各恰 2(vector 槽号, hwiActive=1, IN 先于 OUT);
 *    identity==tick(15)/UART 名单值帧数==0(降噪);
 * 7) 清理。 */

static VOID Scn039HwiHandler(VOID *parm) /* 对齐 HWI_PROC_FUNC: VOID (*)(VOID *parm) */
{
    (VOID)parm;
}

static VOID Scn039SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 vecId = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE; /* 响应层 identity=vector 槽号 */

    /* 步骤1: 归一(HWI|SWTMR) */
    LOS_TraceEventMaskSet(TRACE_HWI_FLAG | TRACE_SWTMR_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 周期定时器(interval=4 tick) */
    ret = LOS_SWTMR_CREATE(4, LOS_SWTMR_MODE_PERIOD, Scn039SwtmrHandler, &swtmrId, 0); /* 4: interval */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 测试中断 */
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn039HwiHandler, NULL); /* 2: 中断优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 软触发×2+N=2 到期窗 */
    LOS_HwiTrigger(HWI_NUM_TEST);
    LOS_TaskDelay(1); /* 1: 间隔 */
    LOS_HwiTrigger(HWI_NUM_TEST);
    LOS_TaskDelay(2 * 4 + 2); /* 2*4+2: N=2 到期窗 */

    /* 步骤5: 停止→静默窗→删除 */
    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(4); /* 4: 静默窗 */
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    /* 步骤6: Stop→dump→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 6-1 SWTMR 全链: CREATE/START/STOP/DELETE 各恰 1, START params==(mode, interval) */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, swtmrId, 0), -1, 0, EXIT);
    ret = (UINT32)TraceScnIndex(frames, frameCnt, SWTMR_START, swtmrId, 0);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    i = (UINT32)ret;
    ICUNIT_GOTO_EQUAL(frames[i].params[0], LOS_SWTMR_MODE_PERIOD, frames[i].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[i].params[1], 4, frames[i].params[1], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_STOP, swtmrId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_DELETE, swtmrId, 0), -1, 0, EXIT);

    /* 6-2 EXPIRED 恰 N=2 条且 STOP 帧后 0 条 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_EXPIRED, swtmrId), 2, 2, EXIT);
    {
        INT32 idxStop = TraceScnIndex(frames, frameCnt, SWTMR_STOP, swtmrId, 0);
        for (i = 0; i < frameCnt; i++) {
            if ((frames[i].eventType == SWTMR_EXPIRED) && (frames[i].identity == swtmrId) &&
                (TraceScnBefore(&frames[idxStop], &frames[i]) == TRUE)) {
                ICUNIT_GOTO_EQUAL(0, 1, i, EXIT); /* STOP 帧后不应再有 EXPIRED */
            }
        }
    }

    /* 6-3 HWI API 帧: CREATE(+SHARE)/ENABLE 各恰 1(外部号); TRIGGER 恰 2(hwiActive=0) */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, HWI_CREATE, HWI_NUM_TEST, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, HWI_CREATE_SHARE, HWI_NUM_TEST, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, HWI_ENABLE, HWI_NUM_TEST, 0), -1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST), 2, 2, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == HWI_TRIGGER) && (frames[i].identity == HWI_NUM_TEST)) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[i], 0), TRUE, 0, EXIT);
        }
    }

    /* 6-4 响应层(旅程级存在性): IN/OUT 各恰 2(vector 槽号)且每对 IN 先于 OUT。
     * 去重瘦身(20261126 检视去重批次): hwiActive 逐帧/对间不交叉/去重等 IN/OUT 深度断言
     * 与 ItLosTrace040(M=8 配对率专项)同场景重复, 二选一归 040 承载, 本旅程用例只保留
     * 端到端叙事所需的存在性与基本序 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, vecId), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, vecId), 2, 2, EXIT);
    {
        INT32 idxIn = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecId, 0);
        INT32 idxOut = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecId, 0);
        ICUNIT_GOTO_NOT_EQUAL(idxIn, -1, idxIn, EXIT);
        ICUNIT_GOTO_NOT_EQUAL(idxOut, -1, idxOut, EXIT);
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxIn], &frames[idxOut]), TRUE, 0, EXIT);
    }

    /* 6-5 默认过滤降噪: tick 的 IN/OUT 帧==0、TRIGGER 帧==0(按真实 vector 槽号 15 断言——
     * 不得用 OS_TICK_INT_NUM: 用例 TU 同样只见 0xff 兜底, 断言会空洞通过) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, TRACE_SCN_TICK_VEC), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, TRACE_SCN_TICK_VEC), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_TRIGGER, TRACE_SCN_TICK_VEC), 0, 0, EXIT);

EXIT:
    (VOID)LOS_SwtmrDelete(swtmrId);
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace039(VOID)
{
    TEST_ADD_CASE("ItLosTrace039", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
