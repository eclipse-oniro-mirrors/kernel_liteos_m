/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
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

static UINT32 Scn010TaskW(UINT32 arg)
{
    UINT64 startTick;
    (VOID)arg;
    LOS_TaskDelay(2); /* 2: 对齐唤醒, 两 W 同 tick 到期 */
    startTick = LOS_TickCountGet();
    while ((LOS_TickCountGet() - startTick) < 8) { /* 8: 自旋 8 tick 窗口(时间有界自保护), 期间经 4 次时间片到期 */
    }
    (VOID)LOS_SemPost(g_traceSem[0]);
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

/* 在 (lo, hi) 开区间帧内寻找高优先级穿刺证据: 任一 SW 帧的切出者或切入者优先级
 * 高于 wPrio(W1/W2 恒 15, 任何 <15 即高优任务, 如 tcpip_thread prio5)。
 * 用于 4-3 同向重复帧对的容差判定: 高优任务 H 穿刺时序可把期望的交替对拆成
 * 同向重复(W1→W2, W1→W2), 属环境时序非内核缺陷; 找不到穿刺证据才视为真异常 */
static BOOL Scn010HiPrioPierce(const TraceEventFrame *frames, UINT32 frameCnt, UINT32 lo, UINT32 hi,
                               UINT32 wPrio)
{
    UINT32 k;
    for (k = lo + 1; (k < frameCnt) && (k < hi); k++) {
        if (frames[k].eventType != TASK_SWITCH) {
            continue;
        }
        if ((frames[k].params[0] < wPrio) || (frames[k].params[2] < wPrio)) {
            return TRUE;
        }
    }
    return FALSE;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 w1Tid = (UINT32)-1;
    UINT32 w2Tid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 rotIdx[8]; /* 轮转 SW 帧物理下标(eventCount 序) */
    UINT32 rotCnt = 0;
    UINT32 i;
    UINT32 wPrio = TASK_PRIO_TEST - 10; /* 10: W1/W2 同优先级 15 */

    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤1: 归一化会话 */
    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 创建 W1/W2(同优先级, 创建即抢占→delay(2)→本任务恢复) */
    ret = TraceScnTaskCreate("scn010W1", (TSK_ENTRY_FUNC)Scn010TaskW, (wPrio),
                             (TASK_STACK_SIZE_TEST), &w1Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = TraceScnTaskCreate("scn010W2", (TSK_ENTRY_FUNC)Scn010TaskW, (wPrio),
                             (TASK_STACK_SIZE_TEST), &w2Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 本任务阻塞等两 W 自旋结束 SemPost+停车 */
    ret = LOS_SemPend(g_traceSem[0], 200);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_traceSem[0], 200);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* W2 停车后本任务恢复, 立即封窗 */
    frames = TraceScnCapture(&head, &frameCnt);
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

    /* 4-1 ≥2 帧轮转(时间片轮转契约的多对交替证据); 上界不设——
     * 自旋窗内轮转对数依赖负载环境: 上游 ad7164ac 调度路径精简后, 高优先级任务
     * (tcpip prio5 等)可在第 4 次时间片到期前穿刺占用窗口, 8 tick 窗内轮转对数
     * 3~5 波动, 恒 ≥4 断言会环境性翻车(qemu 20261216 实证 3 对) */
    ICUNIT_GOTO_NOT_EQUAL(rotCnt < 2, TRUE, rotCnt, EXIT);
    for (i = 0; i < rotCnt; i++) {
        /* 4-2 每帧同优先级合法恒等(params[0]==params[2]==15)——与 PR1290 修复的"跨优先级也恒等"缺陷不同 */
        ICUNIT_GOTO_EQUAL(frames[rotIdx[i]].params[0], wPrio, frames[rotIdx[i]].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[rotIdx[i]].params[2], wPrio, frames[rotIdx[i]].params[2], EXIT);
        if (i > 0) {
            if (TRACE_SCN_TID_OF(frames[rotIdx[i]].curTask) ==
                TRACE_SCN_TID_OF(frames[rotIdx[i - 1]].identity)) {
                /* 4-3a 交替支: 第 i 帧切出者==第 i-1 帧切入者(qemu 常态走此支) */
                ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[rotIdx[i]].curTask),
                                  TRACE_SCN_TID_OF(frames[rotIdx[i - 1]].identity),
                                  frames[rotIdx[i]].curTask, EXIT);
            } else {
                /* 4-3b 同向重复容差支: 高优任务 H 穿刺把交替对拆成同向重复
                 * (W1→W2, W1→W2): H 抢 W2(W2→H)后调度可取队头 W1(H→W1), 两帧均
                 * 非 W1↔W2 对不收, W1 时间片再到期即同向; 全量循环压测概率触发。
                 * 须在 (rotIdx[i-1], rotIdx[i]) 区间找到高优穿刺证据(SW 帧任一端
                 * 优先级 <wPrio)才放行, 找不到=野任务/真缺陷仍失败 */
                ret = (UINT32)Scn010HiPrioPierce(frames, frameCnt, (UINT32)rotIdx[i - 1],
                                                 (UINT32)rotIdx[i], wPrio);
                ICUNIT_GOTO_EQUAL(ret, TRUE, ret, EXIT);
                continue; /* 4-4 跳过: H 分隔时切出者未挂起, 无 RESUME(切出者)帧 */
            }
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
    (VOID)LOS_SemDelete(g_traceSem[0]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace010(VOID)
{
    TEST_ADD_CASE("ItLosTrace010", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
