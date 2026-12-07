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
 * @tc.name      ItLosTrace016
 * @tc.desc      任务族生命周期审计（自删+他删）。
 * @tc.coverage branch: los_task.c OsTaskEntry 自动删除 TASK_DELETE + 挂起态他删 TASK_DELETE
 */

/* 用例简要描述: 任务族生命周期审计：DETACHED 任务（默认任务模型）入口函数自然退出触发的自动删除也发 TASK_DELETE 帧（与挂起态他删帧同路径同型），TASK_CREATE/TASK_DELETE 帧配对、identity 两两对账无孤儿
 * 1) 归一(mask=TASK 0x40)+创建初值 0 同步信号量;
 * 2) 任务 A(优先级高于本任务, 抢占运行): 入口 Post 同步信号量后立即 return→自动删除路径;
 *    本任务 pend 命中 A 留下的余量(Pend 不阻塞, 保证 A 完全退出后才继续);
 * 3) 任务 B(优先级低于本任务, 就绪驻留不运行): LOS_TaskSuspend(B)→LOS_TaskDelete(B) 他删路径;
 * 4) Stop→遍历仅按 TASK_CREATE/TASK_DELETE 统计(TASK_SWITCH 洪泛不计数);
 * 5) 断言: CREATE 2 条(identity==A/B)、DELETE 2 条(A 自删帧+B 他删帧)、配对无孤儿;
 * 6) 清理。 */

static UINT32 g_scn016Sem;

static UINT32 Scn016TaskA(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPost(g_scn016Sem); /* 唤醒/预留给本任务, A 自身继续走自然退出 */
    return 0; /* DETACHED 入口 return→OsTaskEntry 自动调 OsTaskDelete(自删帧) */
}

static UINT32 Scn016TaskB(UINT32 arg)
{
    (VOID)arg;
    LOS_TaskDelay(1000); /* 1000: 停车(实际会被本任务挂起+他删) */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 aTid = (UINT32)-1;
    UINT32 bTid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;
    INT32 idxDel;

    ret = LOS_SemCreate(0, &g_scn016Sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤1: 归一 */
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 任务 A(20, 高于本任务)——创建即抢占, Post 后 return 触发自动删除, 本任务恢复 */
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn016TaskA;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 5; /* 5: A 抢占本任务 */
    taskParam.pcName = "scn016A";
    ret = LOS_TaskCreate(&aTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* A 已 Post(余量 1)并完全退出(自动删除)后才回到本任务 */
    ret = LOS_SemPend(g_scn016Sem, 50); /* 50: 命中余量不阻塞 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 任务 B(26, 低于本任务, 就绪驻留)→Suspend→Delete 他删路径 */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn016TaskB;
    taskParam.usTaskPrio = TASK_PRIO_TEST + 1; /* 26: 低于本任务不抢占 */
    taskParam.pcName = "scn016B";
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TaskSuspend(bTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TaskDelete(bTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: Stop 后按 TASK_CREATE/TASK_DELETE 统计(SWITCH 洪泛不计数) */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 步骤5: 断言——注: A 自删释放 TCB 后 B 复用同一任务 id(实测 aTid==bTid),
     * 帧级以"次序+优先级参数+curTask"区分两旅程, 不能按 identity 分账 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_CREATE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, TRACE_SCN_ID_ANY, 0); /* 第 1 条=A(优先级 20) */
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], OS_TASK_STATUS_SUSPEND, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST - 5, frames[idx].params[1], EXIT);
    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, TRACE_SCN_ID_ANY, 1); /* 第 2 条=B(优先级 26) */
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], TASK_PRIO_TEST + 1, frames[idx].params[1], EXIT);

    /* 删除帧按次序分账: 第 1 条=A 自删帧(curTask==被删者自身), 第 2 条=B 他删帧(curTask==本任务) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    idx = TraceScnIndex(frames, frameCnt, TASK_DELETE, TRACE_SCN_ID_ANY, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), aTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT); /* 自动删除路径 */
    idxDel = idx;
    idx = TraceScnIndex(frames, frameCnt, TASK_DELETE, TRACE_SCN_ID_ANY, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), LOS_CurTaskIDGet(), TRACE_SCN_TID_OF(frames[idx].curTask), EXIT); /* 他删执行者 */
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxDel], &frames[idx]), TRUE, 0, EXIT);
    /* 挂起帧先于 B 他删帧 */
    ret = (UINT32)TraceScnIndex(frames, frameCnt, TASK_SUSPEND, bTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[ret], &frames[idx]), TRUE, 0, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    (VOID)LOS_SemDelete(g_scn016Sem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace016(VOID)
{
    TEST_ADD_CASE("ItLosTrace016", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
