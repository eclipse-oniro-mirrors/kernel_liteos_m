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
 * @tc.name      ItLosTrace008
 * @tc.desc      阻塞唤醒链（延时→唤醒→切换因果序列重建）。
 * @tc.coverage branch: los_task.c TASK_DELAY / los_sched.c OsSchedWake TASK_RESUME / OsSchedResched TASK_SWITCH
 */

/* 用例简要描述: 阻塞唤醒链：TASK_DELAY(3 tick)→切出(DELAY 态)→tick 到期唤醒(hwiActive=1)→切入的因果序列在 dump 帧遍历中可按 eventCount 重建
 * 1) 归一化会话(TASK 掩码)+创建初值 0 信号量;
 * 2) 创建 A(优先级=TASK_PRIO_TEST-5): 置首标志→delay(3)→置次标志→SemPost→delay(100) 停车;
 * 3) 本任务 SemPend(50) 阻塞, tick3 时 A 到期唤醒置标志并 Post 唤醒本任务;
 * 4) 返回后立即 Stop+dump+遍历, 断言因果链: DELAY(A,3) < SW(A→T, DELAY 态) < RESUME(A, hwiActive=1)
 *    < SW(→A) < RESUME(T, curTask=A) < DELAY(A,100) < SW(A→T) < 本任务 pend 切出含 PEND|PEND_TIME 位;
 * 5) 用户侧对账 g_a1st→g_a2nd 置位顺序;
 * 6) 通用清理恢复。 */

static volatile UINT32 g_scn008A1st;
static volatile UINT32 g_scn008A2nd;
static UINT32 g_scn008Sem;

static UINT32 Scn008TaskA(UINT32 arg)
{
    (VOID)arg;
    g_scn008A1st = 1;
    LOS_TaskDelay(3); /* 3: 延时 3 tick, 期间主测试任务 pend 阻塞 */
    g_scn008A2nd = 1;
    (VOID)LOS_SemPost(g_scn008Sem);
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 aTid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx, idxNext;
    const TraceEventFrame *anchor = NULL;

    testTid = LOS_CurTaskIDGet();
    g_scn008A1st = 0;
    g_scn008A2nd = 0;

    ret = LOS_SemCreate(0, &g_scn008Sem); /* 初值 0: 本任务 pend 即阻塞 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤1: 归一化会话 */
    LOS_TraceStop();
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 创建 A(20) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn008TaskA;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 5; /* 5: 优先级差 */
    taskParam.pcName = "scn008A";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    ret = LOS_TaskCreate(&aTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* A 创建即抢占执行置首标志+delay(3), 本任务恢复 */

    /* 步骤3: 本任务阻塞等待, tick3 A 到期唤醒并 Post 唤醒本任务 */
    ret = LOS_SemPend(g_scn008Sem, 50); /* 50: 阻塞等待(窗口预算内) */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 立即封窗+遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 延时切出链: DELAY(A,3) < SW(A→T, oldStatus=DELAY, newPrio=T) */
    idx = TraceScnIndex(frames, frameCnt, TASK_DELAY, aTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], 3, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), aTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);

    anchor = &frames[idx];
    idxNext = TraceScnAfter(frames, frameCnt, anchor, TASK_SWITCH, testTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxNext].curTask), aTid, TRACE_SCN_TID_OF(frames[idxNext].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[0], TASK_PRIO_TEST - 5, frames[idxNext].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[1], OS_TASK_STATUS_DELAY, frames[idxNext].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[2], TASK_PRIO_TEST, frames[idxNext].params[2], EXIT);

    /* 4-2 唤醒帧对: RESUME(A, curTask=非A, hwiActive=1)——tick ISR 内到期唤醒, 与 DELAY(A,3) 时序先后 */
    idxNext = TraceScnAfter(frames, frameCnt, &frames[idx], TASK_RESUME, aTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxNext].curTask), aTid, TRACE_SCN_TID_OF(frames[idxNext].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxNext], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL((UINT32)frames[idxNext].curTime, (UINT32)frames[idx].curTime, 0, EXIT);

    /* 4-3 唤醒即切换: RESUME(A) < SW(identity=A, newPrio=A 原优先级) */
    idx = TraceScnAfter(frames, frameCnt, &frames[idxNext], TASK_SWITCH, aTid);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], TASK_PRIO_TEST - 5, frames[idx].params[2], EXIT);

    /* 4-4 信号量唤醒链: RESUME(T, curTask==A) < DELAY(A,100) < SW(A→T, oldStatus=DELAY)
     * 扫描取 curTask==A 的 RESUME(T) 帧——首个 RESUME(T) 是 A 创建抢占时的
     * OsSchedPreempt 再入队帧(curTask==T 本身), 非本链证据 */
    idx = 0;
    while (idx < (INT32)frameCnt) {
        if ((frames[idx].eventType == TASK_RESUME) && (TRACE_SCN_TID_OF(frames[idx].identity) == testTid) &&
            (TRACE_SCN_TID_OF(frames[idx].curTask) == aTid)) {
            break;
        }
        idx++;
    }
    ICUNIT_GOTO_NOT_EQUAL(idx, (INT32)frameCnt, idx, EXIT);

    anchor = &frames[idx];
    idxNext = TraceScnAfter(frames, frameCnt, anchor, TASK_DELAY, aTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[0], 100, frames[idxNext].params[0], EXIT);

    idx = TraceScnAfter(frames, frameCnt, &frames[idxNext], TASK_SWITCH, testTid);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), aTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], OS_TASK_STATUS_DELAY, frames[idx].params[1], EXIT);

    /* 4-5 本任务 pend 阻塞切出帧: oldStatus 含 PEND 与 PEND_TIME 位(与 DELAY 位可区分) */
    idx = 0;
    while (idx < (INT32)frameCnt) {
        if ((frames[idx].eventType == TASK_SWITCH) && (TRACE_SCN_TID_OF(frames[idx].curTask) == testTid) &&
            ((frames[idx].params[1] & (OS_TASK_STATUS_PEND | OS_TASK_STATUS_PEND_TIME)) ==
             (OS_TASK_STATUS_PEND | OS_TASK_STATUS_PEND_TIME))) {
            break;
        }
        idx++;
    }
    ICUNIT_GOTO_NOT_EQUAL(idx, (INT32)frameCnt, idx, EXIT);

    /* 步骤5: 用户侧对账(置位顺序 a1st→a2nd) */
    ICUNIT_GOTO_EQUAL(g_scn008A1st, 1, g_scn008A1st, EXIT);
    ICUNIT_GOTO_EQUAL(g_scn008A2nd, 1, g_scn008A2nd, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_SemDelete(g_scn008Sem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace008(VOID)
{
    TEST_ADD_CASE("ItLosTrace008", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
