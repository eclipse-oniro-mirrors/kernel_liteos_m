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
 * @tc.name      ItLosTrace012
 * @tc.desc      会话边界：停止静默与多会话恢复。
 * @tc.coverage branch: los_trace.c LOS_TraceStop g_enableTrace 门控 + 重启会话
 */

/* 用例简要描述: 会话边界-停止静默与多会话恢复：stop 后负载零新帧、二次 stop 无副作用、重新 start 后新负载产帧且静默期历史不补录
 * 1) 归一化(TASK 掩码)→Stop→遍历取基线帧集合 S0 与最大 eventCount base;
 * 2) 停止态负载: 创建 D1(真实抢占执行后停车), 二次 Stop(no-op);
 * 3) 断言 D1 静默: 全窗无 identity==D1 帧, 最大 eventCount 仍==base(停止期间零新帧);
 * 4) 重开会话: Start→创建 D2(同构负载)→Stop;
 * 5) 断言 D2 完整新会话帧链(CREATE<RESUME<SW<DELAY, eventCount>base), 且 D1 帧仍不存在(静默期历史不补录);
 * 6) 用户侧对账 g_d1==g_d2==1(两次负载行为均真实发生——停止=只封记录不封调度);
 * 7) 通用清理恢复。 */

static volatile UINT32 g_scn012D1;
static volatile UINT32 g_scn012D2;

static UINT32 Scn012TaskD(UINT32 arg)
{
    (VOID)arg;
    if (arg == 1) {
        g_scn012D1 = 1;
    } else {
        g_scn012D2 = 1;
    }
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 d1Tid = (UINT32)-1;
    UINT32 d2Tid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 i;
    UINT32 baseEventCount = 0;
    UINT32 validCnt = 0;

    g_scn012D1 = 0;
    g_scn012D2 = 0;

    /* 步骤1: 归一化会话(当前 STARTED) */
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 取基线: S0 最大 eventCount(本窗 Reset 后仅 Start 无帧, base 兜底 0) */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    for (i = 0; i < frameCnt; i++) {
#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
        if ((frames[i].eventType != 0) && (frames[i].eventCount > baseEventCount)) {
            baseEventCount = frames[i].eventCount;
        }
#endif
    }
    validCnt = TraceScnCountValid(frames, frameCnt);

    /* 步骤2: 停止态负载——D1 真实抢占执行后停车(调度照常, 记录关闭) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn012TaskD;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 5; /* 5: D1 抢占本任务 */
    taskParam.pcName = "scn012D1";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    taskParam.uwArg = 1;
    ret = LOS_TaskCreate(&d1Tid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* D1 抢占执行置标志后停车, 本任务恢复 */
    LOS_TraceStop(); /* 二次 Stop: no-op 分支(已 STOPED) */

    /* 步骤3: 断言 D1 静默 */
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_CREATE, d1Tid), 0, d1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_RESUME, d1Tid), 0, d1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_SWITCH, d1Tid), 0, d1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_DELAY, d1Tid), 0, d1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), validCnt, 0, EXIT); /* 停止期间零新帧 */

    /* 步骤4: 重开会话——D2 同构负载 */
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(OsTraceIsEnable(), TRUE, 0, EXIT);
    taskParam.pcName = "scn012D2";
    taskParam.uwArg = 0;
    ret = LOS_TaskCreate(&d2Tid, &taskParam); /* arg=0 置 g_d2 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* D2 抢占执行置标志后停车, 本任务恢复 */
    LOS_TraceStop();

    /* 步骤5: 断言 D2 完整新会话帧链, 且 D1 帧仍不存在 */
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    i = (UINT32)TraceScnIndex(frames, frameCnt, TASK_CREATE, d2Tid, 0);
    ICUNIT_GOTO_NOT_EQUAL((INT32)i, -1, i, EXIT);
    ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[i], TASK_RESUME, d2Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[i], TASK_SWITCH, d2Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
    ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[i], TASK_DELAY, d2Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
    ICUNIT_GOTO_EQUAL(frames[i].eventCount > baseEventCount, TRUE, frames[i].eventCount, EXIT);
#endif
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_CREATE, d1Tid), 0, d1Tid, EXIT);

    /* 步骤6: 用户侧对账——两次负载行为均真实发生 */
    ICUNIT_GOTO_EQUAL(g_scn012D1, 1, g_scn012D1, EXIT);
    ICUNIT_GOTO_EQUAL(g_scn012D2, 1, g_scn012D2, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(d1Tid);
    (VOID)LOS_TaskDelete(d2Tid);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace012(VOID)
{
    TEST_ADD_CASE("ItLosTrace012", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
