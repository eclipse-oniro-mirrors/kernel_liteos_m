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
 * @tc.name      ItLosTrace009
 * @tc.desc      优先级变更影响：PRIOSET 帧 old/new 与调度行为对应（含 READY 态无帧负向陷阱）。
 * @tc.coverage branch: los_sched.c OsSchedPrioModify TASK_PRIOSET(READY 早退/阻塞态/运行态自改)
 */

/* 用例简要描述: 优先级变更影响：LOS_TaskPriSet 后 PRIOSET 帧 old/new 与调度行为对应（运行态自改链式咬合、阻塞态改优先级 oldPrio 真实旧值、READY 态改优先级不产帧的负向陷阱）
 * 1) 归一化(TASK 掩码)+创建初值 0 信号量;
 * 2) 运行态自改链式两次: CurTaskPriSet(25→15)→(15→22), 断言 PRIOSET 帧 oldPrio 链式咬合(第 2 帧 oldPrio==第 1 帧 newPrio);
 * 3) 阻塞态目标改优先级: 创建 B(19, 入口 SemPend(100) 阻塞)后 PriSet(B,5)——PRIOSET 帧 oldPrio==CREATE 帧 prio 跨帧一致;
 * 4) 变更生效并抢占: SemPost 后 B 以新优先级 5 抢占(RESUME params[1]==5 < SW newPrio==5);
 * 5) READY 态负向陷阱: 创建 C(23, 就绪驻留不运行)后 PriSet(C,6)——全窗无 identity==C 的 PRIOSET 帧,
 *    但 C 以 6 抢占的 SW 帧存在(变更已生效而帧缺失是源码口径);
 * 6) Stop+遍历+用户侧对账(LosTaskPriGet 与帧内值一致);
 * 7) 清理: 先归还自身优先级 25 再删任务/删信号量/恢复默认态。 */

static volatile UINT32 g_scn009BRan;
static volatile UINT32 g_scn009CFlag;
static UINT32 g_scn009Sem;

static UINT32 Scn009TaskB(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn009Sem, 100); /* 100: pend 阻塞, 等主测试任务改优先级后 Post */
    g_scn009BRan = 1;
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

static UINT32 Scn009TaskC(UINT32 arg)
{
    (VOID)arg;
    g_scn009CFlag = 1;
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 bTid = (UINT32)-1;
    UINT32 cTid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx, idxNext, idxFirst;
    const TraceEventFrame *anchor = NULL;

    testTid = LOS_CurTaskIDGet();
    g_scn009BRan = 0;
    g_scn009CFlag = 0;

    ret = LOS_SemCreate(0, &g_scn009Sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤1: 归一化会话 */
    LOS_TraceStop();
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 运行态自改链式两次(25→15→22) */
    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 10); /* 10: 25→15 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_CurTaskPriSet(TASK_PRIO_TEST - 3); /* 3: 15→22 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 阻塞态目标: 创建 B(19), pend 阻塞后改优先级 19→5 */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn009TaskB;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 6; /* 6: 优先级 19 */
    taskParam.pcName = "scn009B";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* B 抢占本任务 pend 阻塞(初值 0), 本任务(22)恢复 */
    ret = LOS_TaskPriSet(bTid, 5); /* 5: PEND 态改优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 变更生效并抢占: Post→B 以优先级 5 抢占 */
    ret = LOS_SemPost(g_scn009Sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* B 置标志后停车, 本任务恢复 */

    /* 步骤5: READY 态负向陷阱: 创建 C(23)——数值大于本任务当前 22, 就绪驻留不运行 */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn009TaskC;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 2; /* 23 */
    taskParam.pcName = "scn009C";
    ret = LOS_TaskCreate(&cTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TaskPriSet(cTid, 6); /* 6: READY 态早退分支(不产帧)→C 以 6 抢占置标志停车 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* C 以 6 抢占, 置标志停车, 本任务恢复 */

    /* 步骤6: 封窗+遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 6-1 自改帧链: PRIOSET(T, RUNNING, 25→15) 后紧接 PRIOSET(T, RUNNING, 15→22)——链式咬合 */
    idx = TraceScnIndex(frames, frameCnt, TASK_PRIOSET, testTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), testTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], OS_TASK_STATUS_RUNNING, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], TASK_PRIO_TEST - 10, frames[idx].params[2], EXIT);

    idxNext = TraceScnIndex(frames, frameCnt, TASK_PRIOSET, testTid, 1);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[0], OS_TASK_STATUS_RUNNING, frames[idxNext].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[1], TASK_PRIO_TEST - 10, frames[idxNext].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[2], TASK_PRIO_TEST - 3, frames[idxNext].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idx], &frames[idxNext]), TRUE, 0, EXIT);

    /* 6-2 阻塞态帧: CREATE(B, prio 19) < PRIOSET(B, PEND|PEND_TIME, 19→5)——跨帧一致 */
    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, bTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST - 6, frames[idx].params[1], EXIT);

    anchor = &frames[idx];
    idxNext = TraceScnAfter(frames, frameCnt, anchor, TASK_PRIOSET, bTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[0], (OS_TASK_STATUS_PEND | OS_TASK_STATUS_PEND_TIME),
                      frames[idxNext].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[1], TASK_PRIO_TEST - 6, frames[idxNext].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxNext].params[2], 5, frames[idxNext].params[2], EXIT);

    /* 6-3 变更后调度行为与帧对账: RESUME(B, prio 5) < SW(T→B, newPrio 5) */
    idxFirst = TraceScnAfter(frames, frameCnt, &frames[idxNext], TASK_RESUME, bTid);
    ICUNIT_GOTO_NOT_EQUAL(idxFirst, -1, idxFirst, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxFirst].params[1], 5, frames[idxFirst].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxFirst].curTask), testTid, TRACE_SCN_TID_OF(frames[idxFirst].curTask), EXIT);

    idx = TraceScnAfter(frames, frameCnt, &frames[idxFirst], TASK_SWITCH, bTid);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), testTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], TASK_PRIO_TEST - 3, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], OS_TASK_STATUS_READY, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], 5, frames[idx].params[2], EXIT);

    /* 6-4 负向陷阱: 全窗不存在 PRIOSET 且 identity==cTid 的帧(READY 态早退不产帧) */
    idx = TraceScnIndex(frames, frameCnt, TASK_PRIOSET, cTid, 0);
    ICUNIT_GOTO_EQUAL(idx, -1, idx, EXIT);

    /* 6-5 变更行为可证: CREATE(C, 23) 后存在 SW(T→C, newPrio==6) 抢占帧(变更已生效而帧缺失) */
    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, cTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST - 2, frames[idx].params[1], EXIT);
    idxNext = TraceScnAfter(frames, frameCnt, &frames[idx], TASK_RESUME, cTid);
    ICUNIT_GOTO_NOT_EQUAL(idxNext, -1, idxNext, EXIT);
    idx = TraceScnAfter(frames, frameCnt, &frames[idxNext], TASK_SWITCH, cTid);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), testTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], 6, frames[idx].params[2], EXIT);

    /* 步骤7: 用户侧优先级查询与帧内值一致 */
    ret = LOS_TaskPriGet(bTid);
    ICUNIT_GOTO_EQUAL(ret, 5, ret, EXIT);
    ret = LOS_TaskPriGet(cTid);
    ICUNIT_GOTO_EQUAL(ret, 6, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_scn009BRan, 1, g_scn009BRan, EXIT);
    ICUNIT_GOTO_EQUAL(g_scn009CFlag, 1, g_scn009CFlag, EXIT);

EXIT:
    /* 清理: 先归还自身优先级 25(避免残留), 再删任务/信号量并恢复默认态 */
    (VOID)LOS_CurTaskPriSet(TASK_PRIO_TEST);
    (VOID)LOS_TaskDelete(bTid);
    (VOID)LOS_TaskDelete(cTid);
    (VOID)LOS_SemDelete(g_scn009Sem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace009(VOID)
{
    TEST_ADD_CASE("ItLosTrace009", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
