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
 * @tc.name      ItLosTrace011
 * @tc.desc      调度叙事可重建性对账（三任务接力链）。
 * @tc.coverage branch: OsSchedResched TASK_SWITCH 全字段与任务表对账
 */

/* 用例简要描述: 调度叙事可重建性判定：三任务信号量接力链的切换帧序列（eventCount 序）与用户侧执行顺序数组逐字段对账一致
 * 1) 归一化(TASK 掩码)+创建 s1/s2(初值 0);
 * 2) 创建 A(TASK_PRIO_TEST-5): g_order 记 'A'→Post(s1)→停车; 创建 B(TASK_PRIO_TEST-4):
 *    Pend(s1) 命中余量→记 'B'→Post(s2)→停车; 创建 C(TASK_PRIO_TEST-3): Pend(s2)→记 'C'→停车;
 * 3) 三任务接力(每任务抢占执行后停车, 本任务无阻塞等待, 帧序确定);
 * 4) 立即 Stop+遍历: 本任务与 A/B/C 间的 SW 帧按 eventCount 序恰为
 *    (T→A)(A→T)(T→B)(B→T)(T→C)(C→T), 各帧 params 逐字段对账——帧链重放执行序==g_order;
 * 5) 每任务 CREATE/RESUME 帧对齐(CREATE(params[0]==SUSPEND, params[1]==优先级)<RESUME<首切帧);
 * 6) 通用清理恢复。 */

static CHAR g_scn011Order[4];
static volatile UINT32 g_scn011Idx;
static UINT32 g_scn011S1;
static UINT32 g_scn011S2;

static UINT32 Scn011TaskA(UINT32 arg)
{
    (VOID)arg;
    g_scn011Order[g_scn011Idx++] = 'A';
    (VOID)LOS_SemPost(g_scn011S1);
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

static UINT32 Scn011TaskB(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn011S1, 50); /* 50: A 已 Post, 命中余量不阻塞 */
    g_scn011Order[g_scn011Idx++] = 'B';
    (VOID)LOS_SemPost(g_scn011S2);
    LOS_TaskDelay(100);
    return 0;
}

static UINT32 Scn011TaskC(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn011S2, 50); /* 50: B 已 Post, 命中余量不阻塞 */
    g_scn011Order[g_scn011Idx++] = 'C';
    LOS_TaskDelay(100);
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 aTid = (UINT32)-1;
    UINT32 bTid = (UINT32)-1;
    UINT32 cTid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 swIdx[8]; /* 期望恰 6 帧 SW: (T→A)(A→T)(T→B)(B→T)(T→C)(C→T); 余量捕捉意外多余帧 */
    UINT32 swCnt = 0;
    UINT32 i;
    static const UINT32 taskPrio[3] = {TASK_PRIO_TEST - 5, TASK_PRIO_TEST - 4, TASK_PRIO_TEST - 3};
    UINT32 taskIds[3];

    testTid = LOS_CurTaskIDGet();
    g_scn011Idx = 0;
    g_scn011Order[0] = '\0';
    g_scn011Order[1] = '\0';
    g_scn011Order[2] = '\0';

    ret = LOS_SemCreate(0, &g_scn011S1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_scn011S2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤1: 归一化会话 */
    LOS_TraceStop();
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 三任务接力创建(各自创建即抢占执行后停车) */
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn011TaskA;
    taskParam.usTaskPrio = taskPrio[0];
    taskParam.pcName = "scn011A";
    ret = LOS_TaskCreate(&aTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn011TaskB;
    taskParam.usTaskPrio = taskPrio[1];
    taskParam.pcName = "scn011B";
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn011TaskC;
    taskParam.usTaskPrio = taskPrio[2];
    taskParam.pcName = "scn011C";
    ret = LOS_TaskCreate(&cTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* C 停车后本任务恢复 */

    taskIds[0] = aTid;
    taskIds[1] = bTid;
    taskIds[2] = cTid;

    /* 步骤3: 立即封窗+遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 步骤4: 收集本任务与 A/B/C 之间的 SW 帧(排除 idle/packer 等无关切换) */
    for (i = 0; (i < frameCnt) && (swCnt < 8); i++) {
        if (frames[i].eventType != TASK_SWITCH) {
            continue;
        }
        if ((TRACE_SCN_TID_OF(frames[i].curTask) == testTid) &&
            ((TRACE_SCN_TID_OF(frames[i].identity) == aTid) || (TRACE_SCN_TID_OF(frames[i].identity) == bTid) || (TRACE_SCN_TID_OF(frames[i].identity) == cTid))) {
            swIdx[swCnt++] = (INT32)i;
        } else if ((TRACE_SCN_TID_OF(frames[i].identity) == testTid) &&
            ((TRACE_SCN_TID_OF(frames[i].curTask) == aTid) || (TRACE_SCN_TID_OF(frames[i].curTask) == bTid) || (TRACE_SCN_TID_OF(frames[i].curTask) == cTid))) {
            swIdx[swCnt++] = (INT32)i;
        }
    }
    ICUNIT_GOTO_EQUAL(swCnt, 6, swCnt, EXIT); /* 恰 6 帧, 无多余接力切换 */

    /* 4-1 帧链重放: (T→A)(A→T)(T→B)(B→T)(T→C)(C→T) */
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[0]].curTask), testTid, TRACE_SCN_TID_OF(frames[swIdx[0]].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[0]].identity), aTid, frames[swIdx[0]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[1]].curTask), aTid, TRACE_SCN_TID_OF(frames[swIdx[1]].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[1]].identity), testTid, frames[swIdx[1]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[2]].curTask), testTid, TRACE_SCN_TID_OF(frames[swIdx[2]].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[2]].identity), bTid, frames[swIdx[2]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[3]].curTask), bTid, TRACE_SCN_TID_OF(frames[swIdx[3]].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[3]].identity), testTid, frames[swIdx[3]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[4]].curTask), testTid, TRACE_SCN_TID_OF(frames[swIdx[4]].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[4]].identity), cTid, frames[swIdx[4]].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[5]].curTask), cTid, TRACE_SCN_TID_OF(frames[swIdx[5]].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[swIdx[5]].identity), testTid, frames[swIdx[5]].identity, EXIT);

    /* 4-2 逐帧参数对账: 抢占帧 oldPrio=T/oldStatus=READY/newPrio=任务优先级; 回切帧 oldStatus=DELAY */
    ICUNIT_GOTO_EQUAL(frames[swIdx[0]].params[0], TASK_PRIO_TEST, frames[swIdx[0]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[0]].params[1], OS_TASK_STATUS_READY, frames[swIdx[0]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[0]].params[2], taskPrio[0], frames[swIdx[0]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[1]].params[0], taskPrio[0], frames[swIdx[1]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[1]].params[1], OS_TASK_STATUS_DELAY, frames[swIdx[1]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[1]].params[2], TASK_PRIO_TEST, frames[swIdx[1]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[2]].params[0], TASK_PRIO_TEST, frames[swIdx[2]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[2]].params[2], taskPrio[1], frames[swIdx[2]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[3]].params[0], taskPrio[1], frames[swIdx[3]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[3]].params[1], OS_TASK_STATUS_DELAY, frames[swIdx[3]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[4]].params[0], TASK_PRIO_TEST, frames[swIdx[4]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[4]].params[2], taskPrio[2], frames[swIdx[4]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[5]].params[0], taskPrio[2], frames[swIdx[5]].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[swIdx[5]].params[1], OS_TASK_STATUS_DELAY, frames[swIdx[5]].params[1], EXIT);

    /* 步骤5: 每任务 CREATE/RESUME 对齐(CREATE(SUSPEND, prio) < RESUME < 首个切入 SW) */
    for (i = 0; i < 3; i++) {
        INT32 idxCreate = TraceScnIndex(frames, frameCnt, TASK_CREATE, taskIds[i], 0);
        ICUNIT_GOTO_NOT_EQUAL(idxCreate, -1, idxCreate, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idxCreate].params[0], OS_TASK_STATUS_SUSPEND, frames[idxCreate].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[idxCreate].params[1], taskPrio[i], frames[idxCreate].params[1], EXIT);
        ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[idxCreate], TASK_RESUME, taskIds[i]);
        ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    }

    /* 步骤6: 用户侧对账 g_order==['A','B','C'](帧链重放执行序与之一致) */
    ICUNIT_GOTO_EQUAL(g_scn011Order[0], 'A', g_scn011Order[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_scn011Order[1], 'B', g_scn011Order[1], EXIT);
    ICUNIT_GOTO_EQUAL(g_scn011Order[2], 'C', g_scn011Order[2], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    (VOID)LOS_TaskDelete(cTid);
    (VOID)LOS_SemDelete(g_scn011S1);
    (VOID)LOS_SemDelete(g_scn011S2);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace011(VOID)
{
    TEST_ADD_CASE("ItLosTrace011", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
