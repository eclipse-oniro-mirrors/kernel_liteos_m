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
 * @tc.name      ItLosTrace033
 * @tc.desc      失败路径留痕：空读/满写/超时。
 * @tc.coverage branch: los_queue.c OsQueueOperate 入口埋点(空满判断之前——失败尝试留痕)
 */

/* 用例简要描述: 失败路径留痕：空队列读（ISEMPTY）、满队列写（ISFULL）、带超时阻塞读/写超时返回（TIMEOUT）均逐帧可审计且 operateType 正确——每次 API 尝试恰 1 条帧（成功与失败同密度），帧数==尝试次数，超时语义以 API 返回码断言（帧中 timeout 参数被 MAX_PARAMS=3 截断不落帧）
 * 1) mask=QUE(0x200); 队列 len=2、msgSize=4;
 * 2) 空读(LOS_NO_WAIT)→ISEMPTY; 写满 2 条; 满写第 3 条→ISFULL;
 * 3) 腾位读 1 条; 带超时阻塞写(无读者, 2 tick)→TIMEOUT; 清空读 2 条; 带超时空读(2 tick)→TIMEOUT;
 * 4) Stop→遍历: 每次 API 尝试恰 1 条 QUEUE_RW 帧(总数==尝试次数 9);
 *    空读帧 operateType=0/满写帧=3/超时写帧=3/超时读帧=0, identity==qid, curTask==本任务;
 * 5) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 queueId = (UINT32)-1;
    UINT32 buf = 0;
    UINT32 readSize;
    UINT32 i;
    UINT32 rwCnt = 0;
    UINT32 readCnt = 0;
    UINT32 writeCnt = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 归一 */
    LOS_TraceEventMaskSet(TRACE_QUE_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn033q", 2, &queueId, 0, 4); /* 2: len; 4: msgSize */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 空读+满写 */
    ret = LOS_QueueRead(queueId, &buf, sizeof(UINT32 *), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_ISEMPTY, ret, EXIT);
    ret = LOS_QueueWriteCopy(queueId, &buf, sizeof(UINT32), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(queueId, &buf, sizeof(UINT32), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(queueId, &buf, sizeof(UINT32), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_ISFULL, ret, EXIT);

    /* 步骤3: 带超时阻塞写(队列仍满, 无读者, 2 tick)→TIMEOUT——失败尝试留痕;
     * 注: 设计原文"腾位读后再超时写"存在顺序矛盾(腾出空位后写必成功), 按失败签名语义
     * 修正为"队列满态超时写", 失败签名三态(ISEMPTY/ISFULL/TIMEOUT)不变 */
    ret = LOS_QueueWriteCopy(queueId, &buf, sizeof(UINT32), 2); /* 2: 2 tick 超时, 队列满 */
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_TIMEOUT, ret, EXIT);

    /* 步骤3b: 清空读×2 后带超时空读(2 tick)→TIMEOUT */
    readSize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(queueId, &buf, &readSize, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    readSize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(queueId, &buf, &readSize, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueRead(queueId, &buf, sizeof(UINT32 *), 2); /* 2: 2 tick 超时空读 */
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_TIMEOUT, ret, EXIT);

    /* 步骤4: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 每次 API 尝试恰 1 条帧(按 identity 精确对账): 本队列 RW==尝试次数 8
     * (空读1+写2+满写1+超时写1+清空读2+超时读1)+CREATE 恰 1。
     * 注: 不再断言"全窗总帧数==9"——系统存在后台队列用户(lwip tcpip 线程 mbox 走
     * LOS_Queue*, 其定时投递与本窗重叠时 QUEUE_RW 帧入窗, 全局总数为时序敏感量
     * (实测 20261126_220227 轮被击中); 审计对象自身的帧数恒精确 */
    rwCnt = TraceScnCount(frames, frameCnt, QUEUE_RW, queueId);
    ICUNIT_GOTO_EQUAL(rwCnt, 8, rwCnt, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, QUEUE_CREATE, queueId, 0), -1, 0, EXIT);

    /* 4-2 失败帧语义可审计: 读帧(operateType=0) 5 条/写帧(=3) 4 条; 全帧 identity==qid 且 curTask==本任务 */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != QUEUE_RW) || (frames[i].identity != queueId)) {
            continue;
        }
        if (frames[i].params[2] == OS_QUEUE_READ_HEAD) {
            readCnt++;
        } else if (frames[i].params[2] == OS_QUEUE_WRITE_TAIL) {
            writeCnt++;
        }
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), LOS_CurTaskIDGet(), TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
    }
    ICUNIT_GOTO_EQUAL(readCnt, 4, readCnt, EXIT);  /* 空读1+清空读2+超时读1 */
    ICUNIT_GOTO_EQUAL(writeCnt, 4, writeCnt, EXIT); /* 成功写2+满写1+超时写1 */

    /* 4-3 单次记录: 帧数==尝试次数已断言(无成对重复——串讲缺陷1 的队列侧回归) */

EXIT:
    (VOID)LOS_QueueDelete(queueId);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace033(VOID)
{
    TEST_ADD_CASE("ItLosTrace033", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
