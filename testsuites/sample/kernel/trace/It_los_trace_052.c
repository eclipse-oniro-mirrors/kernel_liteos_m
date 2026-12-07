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
 * @tc.name      ItLosTrace052
 * @tc.desc      mask 过滤降噪窗口深度保护。
 * @tc.coverage scenario: 等价类对照——mask 挡在 lite 环外, 目标事件不被高频噪声冲掉
 */

/* 用例简要描述: mask 过滤降噪窗口深度保护：同负载对照实验——全模块 mask 下目标事件被高频噪声冲掉（存活数<8），仅放开目标模块 mask 后 8 条 SEM_POST 全部存活、窗口内噪声帧=0（mask 挡在环外不占窗口深度——“只追踪我关心的”习惯达成，ItLosTrace005 补差）
 * 1) 对照组: mask=0x1FF0 全模块→灌入 4N 条 TASK 噪声+每 N/2 条噪声后 1 条 SEM_POST(共 8 条目标)→Stop→统计存活 SEM_POST;
 * 2) 实验组: Reset→mask=SEM(0x800)→同负载序列→Stop→统计;
 * 3) 断言: 对照组存活<8(噪声冲掉目标); 实验组 SEM_POST 全部存活==8 且窗口内 TASK 噪声帧==0;
 * 4) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 i;
    UINT32 cap;
    UINT32 noisePerGap;
    UINT32 targetCnt;
    UINT32 semAliveCtrl = 0;
    UINT32 semAliveExp = 0;
    UINT32 noiseCntExp = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    testTid = LOS_CurTaskIDGet();

    head = LOS_TraceRecordGet();
    ICUNIT_ASSERT_NOT_EQUAL(head, NULL, 0);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;

    /* 对照组: 全模块 mask, 噪声灌满 4 倍窗口 */
    LOS_TraceEventMaskSet(0x1FF0);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    noisePerGap = cap / 2; /* 每 N/2 条噪声后 1 条目标, 共 8 条目标 */
    for (i = 0; i < 8; i++) { /* 8: 目标事件数 */
        UINT32 j;
        for (j = 0; j < noisePerGap; j++) {
            LOS_TRACE(TASK_DELAY, testTid, 1); /* 1: 高频噪声(全模块窗内入环) */
        }
        LOS_TRACE(SEM_POST, 0x777, 0, 0); /* 目标事件(identity=0x777 特征标记) */
    }
    /* 补灌噪声把早先目标挤出窗口(总噪声>4N) */
    for (i = 0; i < cap * 2; i++) { /* cap*2: 追加噪声量 */
        LOS_TRACE(TASK_DELAY, testTid, 1);
    }
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    semAliveCtrl = TraceScnCount(frames, frameCnt, SEM_POST, 0x777);
    ICUNIT_GOTO_EQUAL(semAliveCtrl < 8, TRUE, semAliveCtrl, EXIT); /* 对照组: 目标被噪声冲掉 */

    /* 实验组: 仅 SEM mask——同负载序列(噪声被挡在 lite 环外) */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (i = 0; i < 8; i++) { /* 8: 目标事件数 */
        UINT32 j;
        for (j = 0; j < noisePerGap; j++) {
            LOS_TRACE(TASK_DELAY, testTid, 1); /* 噪声(SEM 窗外被滤) */
        }
        LOS_TRACE(SEM_POST, 0x777, 0, 0);
    }
    for (i = 0; i < cap * 2; i++) { /* cap*2: 同量追加噪声 */
        LOS_TRACE(TASK_DELAY, testTid, 1);
    }
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    semAliveExp = TraceScnCount(frames, frameCnt, SEM_POST, 0x777);
    targetCnt = TraceScnCountValid(frames, frameCnt);
    noiseCntExp = 0;
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != 0) && (frames[i].eventType != SEM_POST)) {
            noiseCntExp++;
        }
    }
    /* 实验组: 8 条目标全部存活, 窗口内 TASK 噪声帧==0(深度被保护) */
    ICUNIT_GOTO_EQUAL(semAliveExp, 8, semAliveExp, EXIT);
    ICUNIT_GOTO_EQUAL(targetCnt, 8, targetCnt, EXIT);
    ICUNIT_GOTO_EQUAL(noiseCntExp, 0, noiseCntExp, EXIT);

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace052(VOID)
{
    TEST_ADD_CASE("ItLosTrace052", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
