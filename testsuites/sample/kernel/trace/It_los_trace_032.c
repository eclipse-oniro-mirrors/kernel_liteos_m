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
 * @tc.name      ItLosTrace032
 * @tc.desc      WriteHead 插队与 Copy/非 Copy 混合流。
 * @tc.coverage branch: los_queue.c 六入口→operateType 映射(1/3)与 Copy/非 Copy 帧区分
 */

/* 用例简要描述: 队列六入口在数据流中的角色：WriteHead 插队（消费者优先取到队头消息）+ Copy 系与非 Copy 系混合流在帧参数（params[1]=bufferSize）可区分——operateType 序列 [3,3,1,3] 正确、插队帧 seq 早于首读帧、读出顺序=插队消息优先
 * 1) mask=QUE(0x200); 主控单任务(帧序完全确定); 队列 len=4、msgSize=8;
 * 2) 依次 WriteCopy(M1)→WriteCopy(M2)→WriteHeadCopy(M0 插队)→Write(&M3 指针族);
 * 3) ReadCopy×4: 第 1 次==M0(队头插队消息先出), 随后 M1/M2, 第 4 次读回指针解引用==M3;
 * 4) Stop→遍历: RW 帧恰 8 条(4 写 4 读); 写帧 operateType 按 seq 序 [3,3,1,3];
 *    插队帧(operateType=1) seq 早于首条读帧; 非 Copy 写帧 params[1]==sizeof(CHAR*)==4,
 *    Copy 写帧 params[1]==实际长度(4/4/6)——帧参数可区分 Copy/非 Copy;
 * 5) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 queueId = (UINT32)-1;
    static UINT32 msgM1 = 0xB1;
    static UINT32 msgM2 = 0xB2;
    static UINT32 msgM0 = 0xB0;
    static UINT32 msgM3 = 0xB3; /* 非 Copy 指针族: 队列节点存该地址值 */
    UINT32 readVal = 0;
    UINT32 readSize = sizeof(UINT32);
    UINT32 i;
    UINT32 writeSeq[4]; /* 4: 写帧物理下标按 seq 序 */
    UINT32 writeCnt = 0;
    UINT32 readCnt = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    /* 步骤1: 归一(QUE) */
    LOS_TraceEventMaskSet(TRACE_QUE_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 混合写流(4 写: Copy×2+插队 Copy×1+指针族 Write×1) */
    ret = LOS_QueueCreate("scn032q", 4, &queueId, 0, 8); /* 4: len; 8: msgSize */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(queueId, &msgM1, sizeof(UINT32), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(queueId, &msgM2, sizeof(UINT32), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteHeadCopy(queueId, &msgM0, 6, 0); /* 插队(长度 6 与 Copy 写帧可区分) */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWrite(queueId, &msgM3, sizeof(UINT32 *), 0); /* 非 Copy 指针写 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: ReadCopy×4——首读==插队消息, 末读解引用==M3 */
    ret = LOS_QueueReadCopy(queueId, &readVal, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(readVal, msgM0, readVal, EXIT);
    ret = LOS_QueueReadCopy(queueId, &readVal, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(readVal, msgM1, readVal, EXIT);
    ret = LOS_QueueReadCopy(queueId, &readVal, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(readVal, msgM2, readVal, EXIT);
    ret = LOS_QueueReadCopy(queueId, &readVal, &readSize, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* 指针族契约: 节点存地址值本身 → Copy 读回==写入地址, 解引用==M3 内容 */
    ICUNIT_GOTO_EQUAL(readVal, (UINT32)&msgM3, readVal, EXIT);
    ICUNIT_GOTO_EQUAL(*(UINT32 *)(UINTPTR)readVal, msgM3, *(UINT32 *)(UINTPTR)readVal, EXIT);

    /* 步骤4: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 RW 帧恰 8 条(identity==qid): 写 4 读 4 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_RW, queueId), 8, 8, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, QUEUE_CREATE, queueId, 0), -1, 0, EXIT);

    /* 4-2 写帧 operateType 按 seq 序 [3,3,1,3]; 读帧 4 条全 0 */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != QUEUE_RW) || (frames[i].identity != queueId)) {
            continue;
        }
        if (frames[i].params[2] == OS_QUEUE_READ_HEAD) {
            readCnt++;
        } else {
            ICUNIT_GOTO_EQUAL(writeCnt < 4, TRUE, writeCnt, EXIT);
            writeSeq[writeCnt] = i;
            writeCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(writeCnt, 4, writeCnt, EXIT);
    ICUNIT_GOTO_EQUAL(readCnt, 4, readCnt, EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[0]].params[2], OS_QUEUE_WRITE_TAIL, frames[writeSeq[0]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[1]].params[2], OS_QUEUE_WRITE_TAIL, frames[writeSeq[1]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[2]].params[2], OS_QUEUE_WRITE_HEAD, frames[writeSeq[2]].params[2], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[3]].params[2], OS_QUEUE_WRITE_TAIL, frames[writeSeq[3]].params[2], EXIT);

    /* 4-3 插队帧 seq 早于首条读帧(首读读出==M0 队头插队消息——插队语义在帧序上的投影) */
    idx = -1;
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == QUEUE_RW) && (frames[i].identity == queueId) &&
            (frames[i].params[2] == OS_QUEUE_READ_HEAD)) {
            idx = (INT32)i;
            break;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[writeSeq[2]], &frames[idx]), TRUE, 0, EXIT);

    /* 4-4 Copy/非 Copy 帧区分: 非 Copy 写帧(第 4 条) params[1]==sizeof(CHAR*)==4(los_queue.c:559);
     * Copy 写帧 params[1]==实际长度(4/4/6) */
    ICUNIT_GOTO_EQUAL(frames[writeSeq[3]].params[1], sizeof(UINT32 *), frames[writeSeq[3]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[0]].params[1], sizeof(UINT32), frames[writeSeq[0]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[1]].params[1], sizeof(UINT32), frames[writeSeq[1]].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[writeSeq[2]].params[1], 6, frames[writeSeq[2]].params[1], EXIT);

EXIT:
    (VOID)LOS_QueueDelete(queueId);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace032(VOID)
{
    TEST_ADD_CASE("ItLosTrace032", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
