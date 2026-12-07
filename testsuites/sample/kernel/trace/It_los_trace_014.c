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
 * @tc.name      ItLosTrace014
 * @tc.desc      负向与陷阱：mask 静默 + 空槽/环绕遍历。
 * @tc.coverage branch: los_trace.c OsTraceHook mask 过滤 + trace_offline.c 环形环绕覆盖
 */

/* 用例简要描述: 负向与陷阱：mask 不含 TASK 时任务负载静默（对照恢复后可见）、清窗后空槽全零、事件数超容量时环形环绕覆盖且 eventCount 序时序一致
 * Part A mask 静默: MEM 掩码(0x100, 不含 TASK)下任务负载 F1 零 TASK 帧(允许 MEM_INFO 基线帧在);
 *   对照组恢复 TASK 掩码后同构负载 F2 帧恢复存在(静默由掩码引起而非丢事件);
 * Part B 空槽: 清窗后单条 PRIOSET 帧(事件数<容量)→存在全零空槽且空槽数==容量−有效帧数;
 * Part C 环绕: 清窗后翻转自身优先级 60 次(15↔16, 产 60 条 PRIOSET 帧>容量)→有效帧总数==容量
 *   (环绕覆盖最老帧)、PRIOSET(T) 帧数<60(截断丢失)、eventCount 严格递增且 curTime 单调非降;
 * 三段均 Reset 起窗互不污染; 清理: 先归还自身优先级再恢复默认态。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 i;
    UINT32 flip;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 validCnt;
    UINT32 priosetCnt;
    UINT32 slot;

    testTid = LOS_CurTaskIDGet();

    /* Part A: mask=MEM(0x100)——任务负载静默 */
    LOS_TraceStop();
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_MEM_FLAG);
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 5); /* 5: 任务负载(自改优先级) */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST); /* 还原(该 PRIOSET 事件亦应被滤) */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    /* 无任务帧(断言"无 TASK 帧"而非"无帧"——允许 MEM_INFO 基线帧) */
    validCnt = 0;
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != 0) && ((frames[i].eventType & 0xF0) == TRACE_TASK_FLAG)) {
            validCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(validCnt, 0, validCnt, EXIT);

    /* Part A 对照: 恢复 TASK 掩码, 同构负载帧恢复存在 */
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 5);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    priosetCnt = TraceScnCount(frames, frameCnt, TASK_PRIOSET, testTid);
    ICUNIT_GOTO_NOT_EQUAL(priosetCnt, 0, priosetCnt, EXIT); /* 掩码恢复即帧可见——静默由掩码引起 */

    /* Part B: 清窗后单事件——空槽全零 */
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 10); /* 10: 25→15, 产 1 条 PRIOSET */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    validCnt = TraceScnCountValid(frames, frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(validCnt, 0, validCnt, EXIT);
    /* 存在全零空槽且空槽数==容量−有效帧数 */
    slot = 0;
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == 0) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), 0, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
            ICUNIT_GOTO_EQUAL(frames[i].identity, 0, frames[i].identity, EXIT);
            ICUNIT_GOTO_EQUAL(frames[i].params[0], 0, frames[i].params[0], EXIT);
            slot++;
        }
    }
    ICUNIT_GOTO_EQUAL(slot, frameCnt - validCnt, slot, EXIT);

    /* Part C: 翻转 60 次(15↔16)——超容量环绕 */
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (flip = 0; flip < 30; flip++) { /* 30 组双向翻转=60 条 PRIOSET 事件(>容量≈50) */
        (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST - 10);    /* 15 */
        (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST - 10 + 1); /* 16 */
    }
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    /* C-1 有效帧总数==容量(环绕后窗满无空槽) */
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), frameCnt, frameCnt, EXIT);
    /* C-2 PRIOSET(T) 帧数≤容量且<60(最早翻转被覆盖) */
    priosetCnt = TraceScnCount(frames, frameCnt, TASK_PRIOSET, testTid);
    ICUNIT_GOTO_EQUAL(priosetCnt <= frameCnt, TRUE, priosetCnt, EXIT);
    ICUNIT_GOTO_EQUAL(priosetCnt < 60, TRUE, priosetCnt, EXIT);
    /* C-3 环绕遍历时序一致: 按 eventCount 升序排列后 eventCount 严格递增且 curTime 单调非降
     * (环绕后物理序!=时间序, 须先按 eventCount 排序再校验, 设计 147（旧编号）Part C 口径) */
    {
        UINT32 order[128]; /* 128: 帧环容量上限拷贝(PR1372 后 qemu 帧环 69>旧 64 界) */
        UINT32 ordCnt = 0;
        UINT32 a, b;
        for (i = 0; (i < frameCnt) && (ordCnt < 128); i++) {
            if ((frames[i].eventType == TASK_PRIOSET) && (TRACE_SCN_TID_OF(frames[i].identity) == testTid)) {
                order[ordCnt++] = i;
            }
        }
        ICUNIT_GOTO_NOT_EQUAL(ordCnt, 0, ordCnt, EXIT);
#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
        for (a = 1; a < ordCnt; a++) { /* 插入排序按 eventCount 升序 */
            UINT32 key = order[a];
            for (b = a; (b > 0) && (frames[order[b - 1]].eventCount > frames[key].eventCount); b--) {
                order[b] = order[b - 1];
            }
            order[b] = key;
        }
        for (a = 1; a < ordCnt; a++) {
            ICUNIT_GOTO_EQUAL(frames[order[a - 1]].eventCount < frames[order[a]].eventCount, TRUE, a, EXIT);
            ICUNIT_GOTO_EQUAL(frames[order[a - 1]].curTime <= frames[order[a]].curTime, TRUE, a, EXIT);
        }
#endif
    }

EXIT:
    /* 清理: 先归还自身优先级 25 再恢复默认态 */
    (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace014(VOID)
{
    TEST_ADD_CASE("ItLosTrace014", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
