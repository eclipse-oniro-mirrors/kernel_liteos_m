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
 * @tc.name      ItLosTrace057
 * @tc.desc      混合时间线：业务事务（用户A→SEM_POST→用户B）因果序。
 * @tc.coverage scenario: 用户+内核事件同窗混排, eventCount 严格单调, SEM identity 对账(TP8 组合)
 */

/* 用例简要描述: 混合时间线业务事务因果序：mask=SEM 下用户事件A→LOS_SemPost→用户事件B 三帧同窗、顺序与字段正确（帧数恰 3、环序用户A→SEM_POST→用户B、eventCount 严格单调 A<SEM_POST<B、SEM_POST identity==句柄且 curTask==发射任务、用户帧 params 对位——ItLosTrace003 内核直发路径的端到端对照补差）
 * 1) mask=SEM(0x800)+先创建信号量再清窗(其 CREATE 帧不入窗);
 * 2) 用户A(0xFFFFFFF1)→LOS_SemPost(空锁无唤醒, 产 1 条 SEM_POST)→用户B(0xFFFFFFF2);
 * 3) Stop→遍历: 窗内帧总数恰 3(mask 单模块+窗口无让出无打印); 三帧按序 A→SEM_POST→B,
 *    eventCount 严格单调; SEM_POST identity==句柄/curTask==本任务; A/B 帧 params[0]==0xAA/0xBB;
 * 4) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 txTid;
    UINT32 sem = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxA, idxSem, idxB;

    txTid = LOS_CurTaskIDGet();

    ret = LOS_SemCreate(1, &sem); /* 1: 空锁无等待者(Post 不唤醒只计数) */
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 步骤1: mask=SEM+清窗(CREATE 帧被 Reset 清除) */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 业务事务三连 */
    LOS_TRACE_EASY(0x1, txTid, 0xAA); /* 用户 A */
    ret = LOS_SemPost(sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TRACE_EASY(0x2, txTid, 0xBB); /* 用户 B */

    /* 步骤3: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 3-1 窗内帧总数恰 3(无噪声混入) */
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 3, 3, EXIT);

    /* 3-2 三帧定位与顺序 */
    idxA = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x1, txTid, 0);
    idxSem = TraceScnIndex(frames, frameCnt, SEM_POST, sem, 0);
    idxB = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x2, txTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxA, -1, idxA, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxSem, -1, idxSem, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxB, -1, idxB, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxA], &frames[idxSem]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxSem], &frames[idxB]), TRUE, 0, EXIT);

    /* 3-3 字段对账 */
    ICUNIT_GOTO_EQUAL(frames[idxSem].identity, sem, frames[idxSem].identity, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxSem].curTask), txTid, TRACE_SCN_TID_OF(frames[idxSem].curTask), EXIT); /* 内核事件归发射任务 */
    ICUNIT_GOTO_EQUAL(frames[idxA].params[0], 0xAA, frames[idxA].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxB].params[0], 0xBB, frames[idxB].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxA].curTask), txTid, TRACE_SCN_TID_OF(frames[idxA].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxB].curTask), txTid, TRACE_SCN_TID_OF(frames[idxB].curTask), EXIT);

EXIT:
    (VOID)LOS_SemDelete(sem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace057(VOID)
{
    TEST_ADD_CASE("ItLosTrace057", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
