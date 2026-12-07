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
 * @tc.name      ItLosTrace018
 * @tc.desc      队列族生命周期审计失败路径（不产 CREATE 假账）。
 * @tc.coverage branch: los_queue.c OsQueueCreateInternal 成功尾部埋点/越界删除守卫/重复删除 state 参数
 */

/* 用例简要描述: 队列族生命周期审计失败路径：参数非法的创建失败不产 QUEUE_CREATE 假账（埋点在 OsQueueCreateInternal 成功尾部），越界 id 删除不产帧，未创建/重复删除产 QUEUE_DELETE 帧且 params[0] 的 queueState 参数可区分成败（LOS_UNUSED/LOS_USED）
 * 1) 预备(归一前): 创建临时队列后删除——取得确定 UNUSED 的有效索引(过程帧被 Reset 清除);
 * 2) 归一(mask=QUE 0x200);
 * 3) 创建失败三连(queueId=NULL/len=0/maxMsgSize 越界)——各自 API 返回错误且不产帧;
 * 4) 正常创建 Q1(len=2, msgSize=8); 越界删除(索引==LOSCFG_BASE_IPC_QUEUE_LIMIT)不产帧;
 * 5) 未创建索引删除产帧 state==LOS_UNUSED; 删除 Q1 成功产帧 state==LOS_USED;
 *    立即重复删除 Q1 又产帧 state==LOS_UNUSED;
 * 6) Stop→遍历: 有效 CREATE==1(零假账)、state==USED 的 DELETE==1、state==UNUSED 的失败尝试帧==2;
 * 7) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 queueId = (UINT32)-1;
    UINT32 deadId = (UINT32)-1;
    UINT32 outOfRangeId;
    UINT32 i;
    UINT32 deleteUsedCnt = 0;
    UINT32 deleteUnusedCnt = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 预备——取一个确定 UNUSED 的有效索引(创建后删除, 过程帧不进审计窗) */
    ret = LOS_QueueCreate("scn018d", 2, &deadId, 0, 8);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_QueueDelete(deadId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 步骤2: 归一 */
    LOS_TraceEventMaskSet(TRACE_QUE_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 创建失败三连(均提前 return, 不产 CREATE 帧) */
    ret = LOS_QueueCreate("scn018", 2, NULL, 0, 8);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn018", 0, &queueId, 0, 8);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn018", 2, &queueId, 0, 0xFFFF); /* 越界 msgSize(长度超限提前返回) */
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 正常创建 Q1 + 越界删除(索引==LIMIT, 守卫在帧前) */
    ret = LOS_QueueCreate("scn018q", 2, &queueId, 0, 8);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    outOfRangeId = (UINT32)LOSCFG_BASE_IPC_QUEUE_LIMIT;
    ret = LOS_QueueDelete(outOfRangeId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤5: 未创建索引删除(有效索引 UNUSED)→失败帧; Q1 成功删除→USED 帧; 重复删除 Q1→失败帧 */
    ret = LOS_QueueDelete(deadId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤6: Stop 后遍历审计 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 6-1 有效 CREATE==1——三次失败创建 0 假账(埋点在成功尾部) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, TRACE_SCN_ID_ANY), 1, 1, EXIT);

    /* 6-2 DELETE 按 state 分账: 成功(USED)==1, 失败尝试(UNUSED)==2; 越界删除 0 帧(总数==3) */
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType != QUEUE_DELETE) {
            continue;
        }
        if (frames[i].params[0] == LOS_USED) {
            deleteUsedCnt++;
        } else if (frames[i].params[0] == LOS_UNUSED) {
            deleteUnusedCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(deleteUsedCnt, 1, deleteUsedCnt, EXIT);
    ICUNIT_GOTO_EQUAL(deleteUnusedCnt, 2, deleteUnusedCnt, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_DELETE, TRACE_SCN_ID_ANY), 3, 3, EXIT);

    /* 6-3 Q1 配对: 成功删除帧 identity==Q1 且 state==USED */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == QUEUE_DELETE) && (frames[i].identity == queueId) &&
            (frames[i].params[0] == LOS_USED)) {
            break;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(i, frameCnt, i, EXIT);

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace018(VOID)
{
    TEST_ADD_CASE("ItLosTrace018", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
