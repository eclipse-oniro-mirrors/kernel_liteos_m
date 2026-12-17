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
 * @tc.name      ItLosTrace013
 * @tc.desc      会话边界：reset 清窗与多会话叙事隔离。
 * @tc.coverage branch: trace_offline.c OsTraceReset 帧区清零 + 多会话隔离/追加续写
 */

static UINT32 Scn013TaskE(UINT32 arg)
{
    (VOID)arg;
    if (arg == 1) {
        g_traceFlag[0] = 1;
    } else if (arg == 2) { /* 2: E2 */
        g_traceFlag[1] = 1;
    } else {
        g_traceFlag[2] = 1;
    }
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

/* 会话负载: 创建一个 E 任务(抢占执行后停车), 返回任务 id */
static UINT32 Scn013CreateE(UINT32 arg, const CHAR *name)
{
    UINT32 tid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn013TaskE;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 5; /* 5: 抢占本任务 */
    taskParam.pcName = (CHAR *)name;
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    taskParam.uwArg = arg;
    if (LOS_TaskCreate(&tid, &taskParam) != LOS_OK) {
        return (UINT32)-1;
    }
    return tid;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 e1Tid = (UINT32)-1;
    UINT32 e2Tid = (UINT32)-1;
    UINT32 e3Tid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 i;
    INT32 idx;

    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;
    g_traceFlag[2] = 0;

    /* 步骤1: 归一化+会话 1(E1 帧链在窗) */
    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    e1Tid = Scn013CreateE(1, "scn013E1");
    ICUNIT_GOTO_NOT_EQUAL(e1Tid, (UINT32)-1, e1Tid, EXIT);
    LOS_TraceStop();

    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, e1Tid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[idx], TASK_RESUME, e1Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[idx], TASK_SWITCH, e1Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[idx], TASK_DELAY, e1Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);

    /* 步骤2: Stop 态 Reset→帧区全零断言(全部槽位逐字段全零) */
    LOS_TraceReset();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    for (i = 0; i < frameCnt; i++) {
        ICUNIT_GOTO_EQUAL(frames[i].eventType, 0, frames[i].eventType, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), 0, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
        ICUNIT_GOTO_EQUAL((UINT32)frames[i].curTime, 0, (UINT32)frames[i].curTime, EXIT);
        ICUNIT_GOTO_EQUAL(frames[i].identity, 0, frames[i].identity, EXIT);
        ICUNIT_GOTO_EQUAL(frames[i].params[0], 0, frames[i].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[i].params[1], 0, frames[i].params[1], EXIT);
        ICUNIT_GOTO_EQUAL(frames[i].params[2], 0, frames[i].params[2], EXIT);
#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
        ICUNIT_GOTO_EQUAL(frames[i].eventCount, 0, frames[i].eventCount, EXIT);
#endif
    }

    /* 步骤3: 会话 2(E2 在窗, E1 不在——叙事隔离) */
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    e2Tid = Scn013CreateE(2, "scn013E2");
    ICUNIT_GOTO_NOT_EQUAL(e2Tid, (UINT32)-1, e2Tid, EXIT);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, TASK_CREATE, e2Tid, 0), -1, e2Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_CREATE, e1Tid), 0, e1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_RESUME, e1Tid), 0, e1Tid, EXIT);

    /* 步骤4: 追加语义(不 reset): E3 与 E2 同窗共存(eventCount 序) */
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    e3Tid = Scn013CreateE(3, "scn013E3");
    ICUNIT_GOTO_NOT_EQUAL(e3Tid, (UINT32)-1, e3Tid, EXIT);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    idx = TraceScnIndex(frames, frameCnt, TASK_CREATE, e2Tid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ret = (UINT32)TraceScnIndex(frames, frameCnt, TASK_CREATE, e3Tid, 0);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idx], &frames[ret]), TRUE, 0, EXIT); /* E2 先于 E3(追加续写) */

    /* 步骤5: 用户侧对账 */
    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[1], 1, g_traceFlag[1], EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[2], 1, g_traceFlag[2], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(e1Tid);
    (VOID)LOS_TaskDelete(e2Tid);
    (VOID)LOS_TaskDelete(e3Tid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace013(VOID)
{
    TEST_ADD_CASE("ItLosTrace013", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
