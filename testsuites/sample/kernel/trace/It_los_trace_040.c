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
 * 【现象】qemu 上 mask 0x20 窗口在 8 次 delay(1) 期间被 tick IN/OUT 帧灌入(16+ 帧),
 *   环绕把 CREATE/ENABLE/TRIGGER 等叙事帧挤出窗口, 3-1/3-3 断言失真。
 * 【根因】同 172: OsTraceHwiFilter 的 OS_TICK_INT_NUM 在 los_trace.c TU 为兜底 0xff。
 * 【修复方向】tick(15) 帧被默认名单滤除。
 * 【恢复方法】修复合入后 bug_isolate.h 宏置 1, 本用例恢复注册常跑。
 * 【关联】批次问题记录 20261126_0001。
 */
#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

/*
 * @tc.name      ItLosTrace040
 * @tc.desc      HWI_RESPONSE_IN/OUT 配对率与去重。
 * @tc.coverage branch: los_hwi.c OsIntHandle IN/OUT 单发(去重回归) + 响应层 identity 双语义并存
 */

/* 用例简要描述: HWI_RESPONSE_IN/OUT 配对率与去重：M=8 次软触发各恰 8 条、IN 先于 OUT 对间不交叉，帧上下文 curTask=被打断任务且 hwiActive=1，响应层 identity=vector 槽号（外部号+16）与 API 层帧（外部号）两级标识并存——旧版 cnv 双发缺陷1 回归（单发）
 * 1) mask=HWI(0x20); 创建+使能测试中断一次;
 * 2) 循环 M=8 次: LOS_HwiTrigger+TaskDelay(1);
 * 3) TestHwiDelete→Stop→遍历: TRIGGER 恰 8 条(外部号, hwiActive=0);
 *    IN/OUT 各恰 8 条(vector 槽号)——配对率 100% 单发; 第 k 对 IN_k<OUT_k<IN_{k+1};
 *    每条 IN/OUT curTask==本任务且 hwiActive==1;
 * 4) 清理。 */

static VOID Scn040HwiHandler(VOID *parm)
{
    (VOID)parm;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 k;
    const UINT32 trigTimes = 8; /* 8: M 次 */
    UINT32 vecId = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 归一(HWI) */
    LOS_TraceEventMaskSet(TRACE_HWI_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn040HwiHandler, NULL); /* 2: 中断优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 软触发 M=8 次 */
    for (k = 0; k < trigTimes; k++) {
        LOS_HwiTrigger(HWI_NUM_TEST);
        LOS_TaskDelay(1); /* 1: 间隔(触发即入 ISR, 帧序确定) */
    }
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    /* 步骤3: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 3-1 API 层帧: CREATE(+SHARE)/ENABLE 各 1(外部号); TRIGGER 恰 8(hwiActive=0) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_CREATE, HWI_NUM_TEST), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_ENABLE, HWI_NUM_TEST), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST), trigTimes, trigTimes, EXIT);
    for (k = 0; k < frameCnt; k++) {
        if ((frames[k].eventType == HWI_TRIGGER) && (frames[k].identity == HWI_NUM_TEST)) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[k], 0), TRUE, 0, EXIT);
        }
    }

    /* 3-2 响应层帧: IN/OUT 各恰 8(vector 槽号)——配对率 100% 且单发(去重回归) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, vecId), trigTimes, trigTimes, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, vecId), trigTimes, trigTimes, EXIT);

    /* 3-3 第 k 对 IN_k<OUT_k<IN_{k+1}(对间不交叉); 每条 IN/OUT curTask==本任务且 hwiActive==1 */
    for (k = 0; k < trigTimes; k++) {
        INT32 idxIn = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecId, k);
        INT32 idxOut = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecId, k);
        ICUNIT_GOTO_NOT_EQUAL(idxIn, -1, idxIn, EXIT);
        ICUNIT_GOTO_NOT_EQUAL(idxOut, -1, idxOut, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxIn].curTask), LOS_CurTaskIDGet(), TRACE_SCN_TID_OF(frames[idxIn].curTask), EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxOut].curTask), LOS_CurTaskIDGet(), TRACE_SCN_TID_OF(frames[idxOut].curTask), EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxIn], 1), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxOut], 1), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxIn], &frames[idxOut]), TRUE, k, EXIT);
        if (k > 0) {
            INT32 idxPrevOut = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecId, k - 1);
            ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPrevOut], &frames[idxIn]), TRUE, k, EXIT);
        }
    }

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace040(VOID)
{
    TEST_ADD_CASE("ItLosTrace040", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
