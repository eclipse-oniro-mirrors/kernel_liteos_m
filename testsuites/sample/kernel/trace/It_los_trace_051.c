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
 * @tc.name      ItLosTrace051
 * @tc.desc      reset 重开窗/计数基线/空窗 dump 形态。
 * @tc.coverage branch: LOS_TraceReset 清窗+curIndex 复位+计数不归零(源码结论) + 空窗 dump 负向形态
 */

/* 用例简要描述: reset 重开窗与计数基线与空窗 dump 形态：环绕态下 LOS_TraceReset 清空窗口可重记（不受已环绕状态影响）、reset 后新帧 eventCount 从 C+2 接续（Reset 不清 g_traceEventCount——与用户直觉不同的源码结论，如实断言）、空窗 dump 输出 CurEvtIndex=0+N 行全零帧不崩溃
 * 20261130 场景包含归并: 原 ItLosTrace007（旧编号）(Reset 已初始化即生效)经包含分析确认其负载与断言(Reset 后缓冲有效)被本例环绕态清窗断言覆盖且更强，该用例裁撤归档于批次目录 去重合并归档/。
 * * 1) 构造已环绕态(灌入>cap 条)→Stop→遍历记录最大 eventCount=C;
 * 2) Reset(环绕态下清窗)→Stop 态 dump(空窗形态: 无异常)→遍历: 非零帧==0(清空生效);
 * 3) Start→灌入 K=10 条→Stop→遍历: 新帧自物理 0 号槽起落位(curIndex 复位);
 *    新帧 eventCount>=C+2 接续(Start 后首条为 C+1 语义内的接续——计数基线不归零);
 * 4) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 i;
    UINT32 cap;
    UINT32 maxCount = 0;
    UINT32 minCount = 0xFFFFFFFF;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    testTid = LOS_CurTaskIDGet();

    /* 步骤1: 归一+构造已环绕态 */
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;
    for (i = 0; i < cap + 10; i++) { /* cap+10: 必环绕 */
        LOS_TRACE(TASK_DELAY, testTid, 1); /* 1: 直接注入 */
    }
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), cap, cap, EXIT); /* 已环绕态 */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != 0) && (frames[i].eventCount > maxCount)) {
            maxCount = frames[i].eventCount;
        }
    }

    /* 步骤2: 环绕态 Reset(成功返回不崩溃)→空窗 dump+遍历 */
    LOS_TraceReset();
    LOS_TraceRecordDump(FALSE); /* 空窗 dump: 输出 CurEvtIndex=0+全零行, 须不崩溃 */
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 0, 0, EXIT); /* 窗清空 */

    /* 步骤3: 重开窗灌 K=10 条 */
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (i = 0; i < 10; i++) { /* 10: K 条新帧 */
        LOS_TRACE(TASK_DELAY, testTid, 1);
    }
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    /* 新帧自物理 0 号槽起落位(curIndex 复位可重记) */
    for (i = 0; i < 10; i++) {
        ICUNIT_GOTO_NOT_EQUAL(frames[i].eventType, 0, i, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].identity), testTid, frames[i].identity, EXIT);
        if (frames[i].eventCount < minCount) {
            minCount = frames[i].eventCount;
        }
    }
    /* 新帧 eventCount 从 C+2 接续(Reset 不清计数, 仅 Init 清零——源码结论; Start 后窗口内
     * 首条即接续序列, 以 >= 容差断言计数不归零) */
    ICUNIT_GOTO_EQUAL(minCount > maxCount, TRUE, minCount, EXIT);

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace051(VOID)
{
    TEST_ADD_CASE("ItLosTrace051", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
