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
 * @tc.name      ItLosTrace031
 * @tc.desc      队列+信号量双通道生产消费 N 轮完整叙事。
 * @tc.coverage scenario: WRITE↔READ 配对、POST→PEND 唤醒因果序(唤醒者事件先于被唤醒者恢复后的帧)
 */

/* 用例简要描述: 队列+信号量双通道生产消费 N 轮完整叙事：WRITE↔READ 配对、POST→PEND 唤醒因果序、Reset 窗口零残留，每条消息写读配对、每轮 PEND→WRITE→POST→READ 因果链（唤醒者事件 POST 先于被唤醒者恢复后的帧 R）、帧数=API 尝试次数（单次记录）
 * 1) mask=QUE|SEM(0xA00)→Stop→Reset→Start(窗口零残留);
 * 2) 创建初值 0 信号量与队列(len=N+1, msgSize=4);
 * 3) 创建消费者(优先级高于生产者与主控, 帧序确定) N 轮 {Pend(FOREVER)→QueueRead};
 *    生产者 N 轮 {QueueWrite(&msg[i])→Post}; 指针族契约: 读回地址==写入地址;
 * 4) 主控 pend 完成信号量等双方完成(同步句柄帧不计入审计 identity);
 * 5) Stop→遍历: QUEUE_CREATE/SEM_CREATE 各恰 1 且早于数据流帧; RW 帧恰 2N(写 N/读 N,
 *    operateType 写3读0, curTask 各归其主); 每轮 PEND_i<W_i<POST_i<R_i(eventCount 序);
 * 6) 清理。 */

#define SCN031_ROUNDS 4

static UINT32 g_scn031Sem;
static UINT32 g_scn031Done;
static UINT32 g_scn031Queue;
static UINT32 g_scn031Msg[SCN031_ROUNDS] = {0xA1, 0xA2, 0xA3, 0xA4};
static volatile UINT32 g_scn031ReadOk;

static UINT32 Scn031Consumer(UINT32 arg)
{
    UINT32 i;
    UINT32 buf = 0;
    UINT32 ret;
    (VOID)arg;
    for (i = 0; i < SCN031_ROUNDS; i++) {
        ret = LOS_SemPend(g_scn031Sem, LOS_WAIT_FOREVER);
        if (ret != LOS_OK) {
            return LOS_NOK;
        }
        ret = LOS_QueueRead(g_scn031Queue, &buf, sizeof(UINT32 *), 0);
        if ((ret != LOS_OK) || (buf != (UINT32)&g_scn031Msg[i])) { /* 指针族契约: 读回地址==写入地址 */
            return LOS_NOK;
        }
        g_scn031ReadOk++;
    }
    return LOS_SemPost(g_scn031Done);
}

static UINT32 Scn031Producer(UINT32 arg)
{
    UINT32 i;
    UINT32 ret;
    (VOID)arg;
    for (i = 0; i < SCN031_ROUNDS; i++) {
        ret = LOS_QueueWrite(g_scn031Queue, &g_scn031Msg[i], sizeof(UINT32 *), 0);
        if (ret != LOS_OK) {
            return LOS_NOK;
        }
        ret = LOS_SemPost(g_scn031Sem);
        if (ret != LOS_OK) {
            return LOS_NOK;
        }
    }
    return LOS_SemPost(g_scn031Done);
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 consTid = (UINT32)-1;
    UINT32 prodTid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxPend, idxWrite, idxPost, idxRead;
    const TraceEventFrame *anchor = NULL;
    UINT32 i;
    UINT32 writeCnt = 0;
    UINT32 readCnt = 0;

    g_scn031ReadOk = 0;

    /* 同步信号量(窗口外创建, 其帧不计入审计 identity) */
    ret = LOS_SemCreate(0, &g_scn031Done);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 步骤1: 归一(QUE|SEM) */
    LOS_TraceEventMaskSet(TRACE_QUE_FLAG | TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 创建 IPC 资源 */
    ret = LOS_SemCreate(0, &g_scn031Sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn031q", SCN031_ROUNDS + 1, &g_scn031Queue, 0, sizeof(UINT32));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 创建消费者(高优先级先阻塞)与生产者 */
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn031Consumer;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 5; /* 5: 消费者最高, 帧序确定 */
    taskParam.pcName = "scn031C";
    ret = LOS_TaskCreate(&consTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn031Producer;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1; /* 1: 生产者高于主控低于消费者 */
    taskParam.pcName = "scn031P";
    ret = LOS_TaskCreate(&prodTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 主控等双方完成(两个 post 到 done) */
    ret = LOS_SemPend(g_scn031Done, 100);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_scn031Done, 100);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_scn031ReadOk, SCN031_ROUNDS, g_scn031ReadOk, EXIT);

    /* 步骤5: Stop 后遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1' Reset 窗口零残留(order 口径): 本窗 SEM_CREATE/QUEUE_CREATE 均早于全部
     * 审计数据流帧(旧帧零残留; 不按"首个有效帧"断言——系统后台队列用户(lwip mbox)的
     * QUEUE 帧可能穿插, 见 033 注) */
    {
        INT32 idxSemCreate = TraceScnIndex(frames, frameCnt, SEM_CREATE, g_scn031Sem, 0);
        INT32 idxQueCreate = TraceScnIndex(frames, frameCnt, QUEUE_CREATE, g_scn031Queue, 0);
        ICUNIT_GOTO_NOT_EQUAL(idxSemCreate, -1, idxSemCreate, EXIT);
        ICUNIT_GOTO_NOT_EQUAL(idxQueCreate, -1, idxQueCreate, EXIT);
        ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, g_scn031Sem), 1, 1, EXIT);
        ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, g_scn031Queue), 1, 1, EXIT);
        for (i = 0; i < frameCnt; i++) {
            if (((frames[i].eventType == SEM_PEND) || (frames[i].eventType == SEM_POST) ||
                 (frames[i].eventType == QUEUE_RW)) &&
                (frames[i].identity == g_scn031Sem || frames[i].identity == g_scn031Queue)) {
                ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxSemCreate], &frames[i]), TRUE, i, EXIT);
                ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxQueCreate], &frames[i]), TRUE, i, EXIT);
            }
        }
    }

    /* 5-1 创建帧恰 1 且早于全部数据流帧 */
    idxWrite = TraceScnIndex(frames, frameCnt, QUEUE_CREATE, g_scn031Queue, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxWrite, -1, idxWrite, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxWrite].params[0], SCN031_ROUNDS + 1, frames[idxWrite].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxWrite].params[1], sizeof(UINT32), frames[idxWrite].params[1], EXIT);
    idxPost = TraceScnIndex(frames, frameCnt, SEM_CREATE, g_scn031Sem, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxPost, -1, idxPost, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPost].params[1], 0, frames[idxPost].params[1], EXIT);

    /* 5-2 RW 帧恰 2N(写 N 条 operateType=3/curTask=生产者; 读 N 条 operateType=0/curTask=消费者) */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != QUEUE_RW) || (frames[i].identity != g_scn031Queue)) {
            continue;
        }
        if ((frames[i].params[2] == OS_QUEUE_WRITE_TAIL) && (TRACE_SCN_TID_OF(frames[i].curTask) == prodTid)) {
            writeCnt++;
        } else if ((frames[i].params[2] == OS_QUEUE_READ_HEAD) && (TRACE_SCN_TID_OF(frames[i].curTask) == consTid)) {
            readCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(writeCnt, SCN031_ROUNDS, writeCnt, EXIT);
    ICUNIT_GOTO_EQUAL(readCnt, SCN031_ROUNDS, readCnt, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_RW, g_scn031Queue),
                      2 * SCN031_ROUNDS, 2 * SCN031_ROUNDS, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_PEND, g_scn031Sem), SCN031_ROUNDS, SCN031_ROUNDS, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_POST, g_scn031Sem), SCN031_ROUNDS, SCN031_ROUNDS, EXIT);

    /* 5-3 每轮因果链 PEND_i < W_i < POST_i < R_i(唤醒者事件先于被唤醒者恢复后的帧) */
    anchor = NULL;
    for (i = 0; i < SCN031_ROUNDS; i++) {
        if (anchor == NULL) {
            idxPend = TraceScnIndex(frames, frameCnt, SEM_PEND, g_scn031Sem, (UINT16)i);
        } else {
            idxPend = TraceScnAfter(frames, frameCnt, anchor, SEM_PEND, g_scn031Sem);
        }
        ICUNIT_GOTO_NOT_EQUAL(idxPend, -1, idxPend, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPend].curTask), consTid, TRACE_SCN_TID_OF(frames[idxPend].curTask), EXIT);

        anchor = &frames[idxPend];
        idxWrite = TraceScnAfter(frames, frameCnt, anchor, QUEUE_RW, g_scn031Queue);
        ICUNIT_GOTO_NOT_EQUAL(idxWrite, -1, idxWrite, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idxWrite].params[2], OS_QUEUE_WRITE_TAIL, frames[idxWrite].params[2], EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxWrite].curTask), prodTid, TRACE_SCN_TID_OF(frames[idxWrite].curTask), EXIT);

        anchor = &frames[idxWrite];
        idxPost = TraceScnAfter(frames, frameCnt, anchor, SEM_POST, g_scn031Sem);
        ICUNIT_GOTO_NOT_EQUAL(idxPost, -1, idxPost, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPost].curTask), prodTid, TRACE_SCN_TID_OF(frames[idxPost].curTask), EXIT);

        anchor = &frames[idxPost];
        idxRead = TraceScnAfter(frames, frameCnt, anchor, QUEUE_RW, g_scn031Queue);
        ICUNIT_GOTO_NOT_EQUAL(idxRead, -1, idxRead, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idxRead].params[2], OS_QUEUE_READ_HEAD, frames[idxRead].params[2], EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxRead].curTask), consTid, TRACE_SCN_TID_OF(frames[idxRead].curTask), EXIT);

        anchor = &frames[idxRead];
    }

EXIT:
    (VOID)LOS_TaskDelete(consTid);
    (VOID)LOS_TaskDelete(prodTid);
    (VOID)LOS_QueueDelete(g_scn031Queue);
    (VOID)LOS_SemDelete(g_scn031Sem);
    (VOID)LOS_SemDelete(g_scn031Done);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace031(VOID)
{
    TEST_ADD_CASE("ItLosTrace031", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
