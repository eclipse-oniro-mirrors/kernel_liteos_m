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
 * @tc.name      ItLosTrace015
 * @tc.desc      全家桶起停旅程配对审计（5 IPC 族）。
 * @tc.coverage branch: queue/sem/mux/event/swtmr 六对象族 CREATE/DELETE/使用帧审计
 */

/* 用例简要描述: 全家桶起停旅程配对审计：一次旅程创建队列/信号量/互斥锁/事件/软件定时器 5 类对象→各执行一轮典型使用→全部删除→停止导出后按族 CREATE/DELETE 配对审计（配对率 100% 无孤儿）
 * 1) 归一: mask=QUE|EVENT|SEM|MUX|SWTMR(0x1E80)→Stop→Reset→Start(Reset 后有效帧==0);
 * 2) 依次创建队列(len=2,msgSize=8)/信号量(count=1)/互斥锁/事件/周期定时器(interval=1000 挡住到期);
 * 3) 各一轮典型使用: 队列 WriteCopy→ReadCopy, 信号量 Pend(NO_WAIT)→Post, 互斥锁 Pend→Post,
 *    事件 Write(0x1)→Read(OR,NO_WAIT), 定时器 Start→Stop;
 * 4) 全部删除(定时器 Stop 后 Delete)→Stop→帧遍历按族统计;
 * 5) 断言: 每族 CREATE==有效 DELETE==1(identity==句柄, SEM/EVENT ret==LOS_OK, QUEUE state==USED),
 *    使用类帧齐全且参数抽检正确, 有效帧总数==旅程预算 20(防回卷丢帧);
 * 6) 清理: 恢复默认 mask+STARTED。 */

static VOID Scn015SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 queueId = (UINT32)-1;
    UINT32 semId = (UINT32)-1;
    UINT32 muxId = (UINT32)-1;
    UINT32 swtmrId = (UINT32)-1;
    static EVENT_CB_S eventCb;
    UINT32 readBuf = 0;
    UINT32 readSize;
    INT32 idx;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    (VOID)memset_s(&eventCb, sizeof(EVENT_CB_S), 0, sizeof(EVENT_CB_S));

    /* 步骤1: 归一(五族 mask 0x1E80) */
    LOS_TraceEventMaskSet(TRACE_QUE_FLAG | TRACE_EVENT_FLAG | TRACE_SEM_FLAG | TRACE_MUX_FLAG | TRACE_SWTMR_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet(); /* Reset 后未产帧, 校验空窗 */
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 0, 0, EXIT);

    /* 步骤2: 创建 5 类对象 */
    ret = LOS_QueueCreate("scn015q", 2, &queueId, 0, 8); /* 2: 队列长度; 8: 消息尺寸 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(1, &semId); /* 1: 初值 1 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxCreate(&muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventInit(&eventCb);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SWTMR_CREATE(1000, LOS_SWTMR_MODE_PERIOD, Scn015SwtmrHandler, &swtmrId, 0); /* 1000: 挡住到期 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 各一轮典型使用 */
    ret = LOS_QueueWriteCopy(queueId, &readBuf, sizeof(UINT32), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    readSize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(queueId, &readBuf, &readSize, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(semId, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPost(semId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxPend(muxId, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxPost(muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventWrite(&eventCb, 0x1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventRead(&eventCb, 0x1, LOS_WAITMODE_OR, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, 0x1, ret, EXIT); /* EventRead 返回命中事件位(0x1), 非 LOS_OK */
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 全部删除(定时器先 Stop 后 Delete 已完成) */
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventDestroy(&eventCb);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete(muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(semId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤5: Stop 后按族统计审计 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 有效帧总数==旅程预算 20(5 create+10 use+5 delete, 防回卷) */
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 20, TraceScnCountValid(frames, frameCnt), EXIT);

    /* 5-2 每族 CREATE==1 且 identity==句柄, 参数抽检 */
    idx = TraceScnIndex(frames, frameCnt, QUEUE_CREATE, queueId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], 2, frames[idx].params[0], EXIT);        /* len */
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 8, frames[idx].params[1], EXIT);        /* msgSize */
    idx = TraceScnIndex(frames, frameCnt, SEM_CREATE, semId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 1, frames[idx].params[1], EXIT);        /* 初值 1 */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_CREATE, muxId, 0), -1, 0, EXIT);
    idx = TraceScnIndex(frames, frameCnt, EVENT_CREATE, (UINTPTR)&eventCb, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, swtmrId, 0), -1, 0, EXIT);

    /* 5-3 使用类帧齐全+参数抽检(QUEUE_RW 双帧 operateType 写3读0; SEM_PEND count/timeout; SEM_POST type) */
    idx = TraceScnIndex(frames, frameCnt, QUEUE_RW, queueId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], OS_QUEUE_WRITE_TAIL, frames[idx].params[2], EXIT);
    idx = TraceScnIndex(frames, frameCnt, QUEUE_RW, queueId, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], OS_QUEUE_READ_HEAD, frames[idx].params[2], EXIT);
    idx = TraceScnIndex(frames, frameCnt, SEM_PEND, semId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], 1, frames[idx].params[0], EXIT);        /* pend 前 count */
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], LOS_NO_WAIT, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SEM_POST, semId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_PEND, muxId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_POST, muxId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, EVENT_WRITE, (UINTPTR)&eventCb, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, EVENT_READ, (UINTPTR)&eventCb, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_START, swtmrId, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_STOP, swtmrId, 0), -1, 0, EXIT);

    /* 5-4 每族有效 DELETE==1: SEM/EVENT ret==LOS_OK, QUEUE state==USED, MUX count==0 */
    idx = TraceScnIndex(frames, frameCnt, SEM_DELETE, semId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, EVENT_DELETE, (UINTPTR)&eventCb, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, QUEUE_DELETE, queueId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_USED, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MUX_DELETE, muxId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 0, frames[idx].params[1], EXIT);        /* 成功删除 count==0 */
    /* SWTMR_DELETE 帧按入参 id 对账(PR1372 埋点改函数入参, 与 CREATE/START/STOP/EXPIRED 同轴;
     * 原 id 轮换口径见批次问题记录 20261126_0002, 已随上游修复回改) */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_DELETE, swtmrId, 0),
                          -1, 0, EXIT);

    /* 5-5 配对率: 每族 CREATE==有效 DELETE==1(无孤儿) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, queueId),
                      TraceScnCount(frames, frameCnt, QUEUE_DELETE, queueId), 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, semId),
                      TraceScnCount(frames, frameCnt, SEM_DELETE, semId), 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_CREATE, muxId),
                      TraceScnCount(frames, frameCnt, MUX_DELETE, muxId), 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CREATE, (UINTPTR)&eventCb),
                      TraceScnCount(frames, frameCnt, EVENT_DELETE, (UINTPTR)&eventCb), 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_CREATE, swtmrId),
                      TraceScnCount(frames, frameCnt, SWTMR_DELETE, swtmrId),
                      0, EXIT); /* DELETE 帧为入参 id(PR1372 修复后与 CREATE 同轴) */

EXIT:
    /* 清理(无条件, C1): 任何断言失败也释放全部旅程对象(失败路径曾泄漏 5 项资源) */
    (VOID)LOS_SwtmrDelete(swtmrId);
    (VOID)LOS_EventDestroy(&eventCb);
    (VOID)LOS_MuxDelete(muxId);
    (VOID)LOS_SemDelete(semId);
    (VOID)LOS_QueueDelete(queueId);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace015(VOID)
{
    TEST_ADD_CASE("ItLosTrace015", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
