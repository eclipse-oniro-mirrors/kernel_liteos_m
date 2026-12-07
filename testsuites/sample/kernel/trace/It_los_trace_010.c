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
 * @tc.name      ItLosTrace010
 * @tc.desc      同优先级时间片轮转切换序列。
 * @tc.coverage branch: los_sched_tick.c OsSchedTimeSliceReset 时间片耗尽轮转 + OsSchedResched TASK_SWITCH
 */

/* 用例简要描述: 同优先级时间片轮转：两任务交替切换序列在帧遍历中可重建，SW 帧内 oldPrio==newPrio（同优先级合法恒等）且 oldStatus=READY
 * 1) 归一化(TASK 掩码)+创建初值 0 信号量;
 * 2) 创建 W1/W2(同优先级 TASK_PRIO_TEST-10): 入口 delay(2) 对齐唤醒后有界自旋
 *    (TickCountGet 差值窗口 8 tick, 时间片 20000us/100Hz→每 2 tick 轮转一次→≥2 对轮转),
 *    自旋结束 SemPost+delay(100) 停车;
 * 3) 本任务 SemPend(200) 两次等待双 W 停车后立即 Stop+遍历;
 * 4) 断言: ≥2 对交替 SW(W1→W2)/SW(W2→W1)(eventCount 序, oldStatus=READY), 每帧
 *    params[0]==params[2]==同优先级(合法恒等, 注明与 PR1290 修复的跨优先级恒等缺陷的区别),
 *    相邻轮转 SW 之间夹 RESUME(切出者)帧, 轮转期间无第三任务介入帧链;
 * 5) 用户侧对账两次 SemPend 均返回 LOS_OK;
 * 6) 通用清理恢复。 */

static UINT32 g_scn010Sem;

static UINT32 Scn010TaskW(UINT32 arg)
{
    UINT64 startTick;
    (VOID)arg;
    LOS_TaskDelay(2); /* 2: 对齐唤醒, 两 W 同 tick 到期 */
    startTick = LOS_TickCountGet();
    while ((LOS_TickCountGet() - startTick) < 8) { /* 8: 自旋 8 tick 窗口(时间有界自保护), 期间经 4 次时间片到期 */
    }
    (VOID)LOS_SemPost(g_scn010Sem);
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 w1Tid = (UINT32)-1;
    UINT32 w2Tid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 rotIdx[8]; /* 轮转 SW 帧物理下标(eventCount 序) */
    UINT32 rotCnt = 0;
    UINT32 i;
    UINT32 wPrio = TASK_PRIO_TEST - 10; /* 10: W1/W2 同优先级 15 */

    ret = LOS_SemCreate(0, &g_scn010Sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤1: 归一化会话 */
    LOS_TraceStop();
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 创建 W1/W2(同优先级, 创建即抢占→delay(2)→本任务恢复) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn010TaskW;
    taskParam.usTaskPrio = wPrio;
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    taskParam.pcName = "scn010W1";
    ret = LOS_TaskCreate(&w1Tid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    taskParam.pcName = "scn010W2";
    ret = LOS_TaskCreate(&w2Tid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 本任务阻塞等两 W 自旋结束 SemPost+停车 */
    ret = LOS_SemPend(g_scn010Sem, 200);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_scn010Sem, 200);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* W2 停车后本任务恢复, 立即封窗 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 步骤4: 收集轮转 SW 帧(两 W 之间、oldStatus=READY——停车切换的 DELAY 态排除) */
    for (i = 0; (i < frameCnt) && (rotCnt < 8); i++) {
        if ((frames[i].eventType != TASK_SWITCH) ||
            (frames[i].params[1] != OS_TASK_STATUS_READY)) {
            continue;
        }
        if (((TRACE_SCN_TID_OF(frames[i].curTask) == w1Tid) && (TRACE_SCN_TID_OF(frames[i].identity) == w2Tid)) ||
            ((TRACE_SCN_TID_OF(frames[i].curTask) == w2Tid) && (TRACE_SCN_TID_OF(frames[i].identity) == w1Tid))) {
            rotIdx[rotCnt] = (INT32)i;
            rotCnt++;
        }
    }

    /* 4-1 ≥2 对交替: ≥4 帧轮转且方向逐帧交替 */
    ICUNIT_GOTO_NOT_EQUAL(rotCnt < 4, TRUE, rotCnt, EXIT);
    for (i = 0; i < rotCnt; i++) {
        /* 4-2 每帧同优先级合法恒等(params[0]==params[2]==15)——与 PR1290 修复的"跨优先级也恒等"缺陷不同 */
        ICUNIT_GOTO_EQUAL(frames[rotIdx[i]].params[0], wPrio, frames[rotIdx[i]].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[rotIdx[i]].params[2], wPrio, frames[rotIdx[i]].params[2], EXIT);
        if (i > 0) {
            /* 4-3 eventCount 序交替: 第 i 帧切出者==第 i-1 帧切入者 */
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[rotIdx[i]].curTask), TRACE_SCN_TID_OF(frames[rotIdx[i - 1]].identity),
                              frames[rotIdx[i]].curTask, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[rotIdx[i - 1]], &frames[rotIdx[i]]), TRUE, i, EXIT);
            /* 4-4 相邻轮转 SW 之间夹 RESUME(切出者)帧(PendSV 轮转路径先入队后切换) */
            ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[rotIdx[i - 1]],
                                        TASK_RESUME, frames[rotIdx[i]].curTask);
            ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
        }
    }

EXIT:
    (VOID)LOS_TaskDelete(w1Tid);
    (VOID)LOS_TaskDelete(w2Tid);
    (VOID)LOS_SemDelete(g_scn010Sem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace010(VOID)
{
    TEST_ADD_CASE("ItLosTrace010", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
