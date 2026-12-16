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
 * @tc.name      ItLosTrace007
 * @tc.desc      高优先级抢占全旅程叙事（完整分析会话样板）。
 * @tc.coverage interface: LOS_TraceStart/Stop/RecordDump/RecordGet; branch: OsSchedResched TASK_SWITCH
 */

static UINT32 Scn007TaskH(UINT32 arg)
{
    (VOID)arg;
    LOS_TaskDelay(5); /* 5: H 先停车 5 tick, 等 L 起跑后到期唤醒抢占 L */
    g_traceFlag[0] = 1;
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

static UINT32 Scn007TaskL(UINT32 arg)
{
    UINT64 startTick;
    (VOID)arg;
    /* 有界自旋等 H 置标志: 以 tick 差值为上界(H delay(5) 到期必然置标志, 8 tick 窗口
     * 自保护, 硬约束 C2)——迭代次数上界在 qemu 上不可移植(虚拟时钟下 10 万次自旋
     * 不足 1 tick, 实测 140 首版即因 L 过早跑完自旋而 H 未唤醒失败);
     * H 到期后在 tick ISR 中唤醒并抢占本任务 */
    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] == 0) && ((LOS_TickCountGet() - startTick) < 8)) { /* 8: tick 上界 */
    }
    if (g_traceFlag[0] == 0) {
        g_traceFlag[1] = 1; /* 超时自保护, 判定段断言为 0 */
    }
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 hTid = (UINT32)-1;
    UINT32 lTid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 iCreateH, iCreateL, iSwPreempt;
    const TraceEventFrame *anchor = NULL;

    testTid = LOS_CurTaskIDGet();
    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;

    /* 步骤1: 归一化会话 */
    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(OsTraceIsEnable(), TRUE, 0, EXIT);

    /* 步骤2: 创建 H(23)——创建即就绪抢占本测试任务 */
    ret = TraceScnTaskCreate("scn007H", (TSK_ENTRY_FUNC)Scn007TaskH, (TASK_PRIO_TEST - 2),
                             (LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE), &hTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 创建 L(24)——L 抢占本任务自旋, 期间 H 到期抢占 L */
    ret = TraceScnTaskCreate("scn007L", (TSK_ENTRY_FUNC)Scn007TaskL, (TASK_PRIO_TEST - 1),
                             (LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE), &lTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* L 停车后本任务从创建点恢复 */

    /* 步骤4: 负载结束立即 Stop 封窗(防 TracePacker 空转噪声推出叙事帧), dump+机读遍历 */
    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 步骤5: 按 eventCount 序重建叙事链并断言 */
    /* 5-1 H 创建即抢占链: CREATE(H) < RESUME(H) < SW(T→H) < DELAY(H,5) */
    iCreateH = TraceScnIndex(frames, frameCnt, TASK_CREATE, hTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateH].params[0], OS_TASK_STATUS_SUSPEND, frames[iCreateH].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateH].params[1], TASK_PRIO_TEST - 2, frames[iCreateH].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      EXIT);

    anchor = &frames[iCreateH];
    iCreateH = TraceScnAfter(frames, frameCnt, anchor, TASK_RESUME, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[0], TASK_PRIO_TEST, frames[iSwPreempt].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[1], OS_TASK_STATUS_READY, frames[iSwPreempt].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[2], TASK_PRIO_TEST - 2, frames[iSwPreempt].params[2], EXIT);

    anchor = &frames[iSwPreempt];
    iCreateH = TraceScnAfter(frames, frameCnt, anchor, TASK_DELAY, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateH].params[0], 5, frames[iCreateH].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      hTid,
                      TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      EXIT);

    /* 5-2 L 创建即抢占链: CREATE(L, prio 24) < RESUME(L) < SW(T→L) */
    iCreateL = TraceScnIndex(frames, frameCnt, TASK_CREATE, lTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(iCreateL, -1, iCreateL, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateL].params[0], OS_TASK_STATUS_SUSPEND, frames[iCreateL].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateL].params[1], TASK_PRIO_TEST - 1, frames[iCreateL].params[1], EXIT);

    anchor = &frames[iCreateL];
    ICUNIT_GOTO_NOT_EQUAL((INT32)TraceScnAfter(frames, frameCnt, anchor, TASK_RESUME, lTid), -1, 0, EXIT);
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, lTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      testTid,
                      TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[0], TASK_PRIO_TEST, frames[iSwPreempt].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[2], TASK_PRIO_TEST - 1, frames[iSwPreempt].params[2], EXIT);

    /* 5-3 抢占核心帧链: RESUME(H, curTask=L, hwiActive=1) < SW(→H, newPrio=23 且 oldPrio≠23);
     * SW(H) 的 curTask 双支: =L 走直切支(qemu/hi3322); ≠L 走板级容差支(WS63 同 tick
     * 高优先级任务穿刺, 见下方容差支注释) */
    iCreateH = TraceScnIndex(frames, frameCnt, TASK_RESUME, hTid, 1); /* 第 2 个 RESUME(H)=tick 到期唤醒 */
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      lTid,
                      TRACE_SCN_TID_OF(frames[iCreateH].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[iCreateH], 1), TRUE, 0, EXIT);

    anchor = &frames[iCreateH];
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    /* 两支共有核心证据: SW 帧新任务=H(23) 且 oldPrio≠newPrio(PR1290 旧版恒等缺陷) */
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[2], TASK_PRIO_TEST - 2, frames[iSwPreempt].params[2], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(frames[iSwPreempt].params[0], frames[iSwPreempt].params[2],
                          frames[iSwPreempt].params[0], EXIT);
    if (TRACE_SCN_TID_OF(frames[iSwPreempt].curTask) == lTid) {
        /* 直切支(qemu/hi3322 恒走): SW(L→H), oldPrio=24, oldStatus=READY 不含 RUNNING 位
         * (PR1290 修复直接证据, 旧版恒等) */
        ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[0], TASK_PRIO_TEST - 1, frames[iSwPreempt].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[1], OS_TASK_STATUS_READY, frames[iSwPreempt].params[1], EXIT);
    } else {
        /* 容差支(WS63 板级): ShellInputPoll(prio 9, 2-tick 轮询, 见 targets/ws63_m 板
         * uart_porting.c)与 H 的 tick 到期撞同一 tick 边界, 抢先调度把 L→H 直切拆成
         * L→Shell→H, SW(H) 帧 curTask=穿刺者而非 L; 须满足: 穿刺者优先级高于 L(24)、
         * 穿刺者在本 tick 被 ISR 唤醒(RESUME 帧先于本 SW 帧)——排除任意野任务 */
        UINT32 piercerTid;
        INT32 iRes;
        piercerTid = TRACE_SCN_TID_OF(frames[iSwPreempt].curTask);
        ICUNIT_GOTO_EQUAL((frames[iSwPreempt].params[0] < (UINTPTR)(TASK_PRIO_TEST - 1)), TRUE,
                          (UINT32)frames[iSwPreempt].params[0], EXIT);
        iRes = TraceScnAfter(frames, frameCnt, anchor, TASK_RESUME, piercerTid);
        ICUNIT_GOTO_NOT_EQUAL(iRes, -1, iRes, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[iRes], 1), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[iRes], &frames[iSwPreempt]), TRUE, 0, EXIT);
    }

    /* 5-4 停车链尾: DELAY(H,100) < SW(H→L, oldStatus=DELAY) < DELAY(L,100) < SW(L→T, oldStatus=DELAY) */
    anchor = &frames[iSwPreempt];
    iCreateH = TraceScnAfter(frames, frameCnt, anchor, TASK_DELAY, hTid);
    ICUNIT_GOTO_NOT_EQUAL(iCreateH, -1, iCreateH, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateH].params[0], 100, frames[iCreateH].params[0], EXIT);

    anchor = &frames[iCreateH];
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, lTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      hTid,
                      TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[1], OS_TASK_STATUS_DELAY, frames[iSwPreempt].params[1], EXIT);

    anchor = &frames[iSwPreempt];
    iCreateL = TraceScnAfter(frames, frameCnt, anchor, TASK_DELAY, lTid);
    ICUNIT_GOTO_NOT_EQUAL(iCreateL, -1, iCreateL, EXIT);
    ICUNIT_GOTO_EQUAL(frames[iCreateL].params[0], 100, frames[iCreateL].params[0], EXIT);

    anchor = &frames[iCreateL];
    iSwPreempt = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, testTid);
    ICUNIT_GOTO_NOT_EQUAL(iSwPreempt, -1, iSwPreempt, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      lTid,
                      TRACE_SCN_TID_OF(frames[iSwPreempt].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(frames[iSwPreempt].params[1], OS_TASK_STATUS_DELAY, frames[iSwPreempt].params[1], EXIT);

    /* 步骤6: 用户侧对账 */
    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[1], 0, g_traceFlag[1], EXIT);

EXIT:
    /* 步骤7: 通用清理恢复(删停车任务→清窗→恢复默认掩码→恢复 STARTED) */
    (VOID)LOS_TaskDelete(hTid);
    (VOID)LOS_TaskDelete(lTid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace007(VOID)
{
    TEST_ADD_CASE("ItLosTrace007", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
