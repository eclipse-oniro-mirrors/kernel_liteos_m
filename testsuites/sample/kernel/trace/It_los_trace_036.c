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
 * @tc.name      ItLosTrace036
 * @tc.desc      信号量资源计数帧数与计数序列对账。
 * @tc.coverage scenario: POST 帧 post 前计数序列 [0..N-1]/PEND 帧 pend 前计数序列 [N..1] 逐帧对账
 */

/* 用例简要描述: 信号量资源计数：初值 0、生产者 Post N 次、消费者 Pend N 次，帧数与帧内计数序列双重对账——POST 帧 params[1]=post 前 count 序列 [0,1,2,3] 逐帧递增、PEND 帧 params[0]=pend 前 count 序列 [4,3,2,1] 递减可审计、第 N+1 次 Pend 失败留痕（count==0 且 timeout 落帧）
 * 1) mask=SEM(0x800); 主控单任务; SemCreate(0);
 * 2) 生产阶段 Post×4(各 LOS_OK);
 * 3) 消费阶段 Pend(NO_WAIT)×4(各 LOS_OK);
 * 4) 超限负向: 第 5 次 Pend(NO_WAIT)→LOS_ERRNO_SEM_UNAVAILABLE;
 * 5) Stop→遍历: SEM_CREATE 1 条 params=[type,0]; POST 帧恰 4 条 params[1] 序列 [0,1,2,3];
 *    PEND 帧恰 5 条 前 4 条 params[0] 序列 [4,3,2,1]、第 5 条 params[0]==0;
 * 6) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 sem = (UINT32)-1;
    UINT32 i;
    static const UINT32 prePostCount[4] = {0, 1, 2, 3}; /* 4: N=4 轮 post 前 count 序列 */
    static const UINT32 prePendCount[4] = {4, 3, 2, 1};  /* 4: N=4 轮 pend 前 count 序列 */
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    /* 步骤1: 归一 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &sem); /* 初值 0 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 生产阶段 Post×4 */
    for (i = 0; i < 4; i++) { /* 4: N 轮 */
        ret = LOS_SemPost(sem);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    }

    /* 步骤3: 消费阶段 Pend×4 */
    for (i = 0; i < 4; i++) {
        ret = LOS_SemPend(sem, LOS_NO_WAIT);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    }

    /* 步骤4: 超限负向——第 5 次 Pend(count==0 且 timeout==0 分支) */
    ret = LOS_SemPend(sem, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_SEM_UNAVAILABLE, ret, EXIT);

    /* 步骤5: Stop 后遍历对账 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 CREATE 1 条 params=[type,0](初值 0 审计) */
    idx = TraceScnIndex(frames, frameCnt, SEM_CREATE, sem, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 0, frames[idx].params[1], EXIT);

    /* 5-2 POST 帧恰 4 条: params[1]==post 前 count 序列 [0,1,2,3] 逐帧递增 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_POST, sem), 4, 4, EXIT);
    for (i = 0; i < 4; i++) {
        idx = TraceScnIndex(frames, frameCnt, SEM_POST, sem, i);
        ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[1], prePostCount[i], frames[idx].params[1], EXIT);
    }

    /* 5-3 PEND 帧恰 5 条: 前 4 条 params[0]==pend 前 count 序列 [4,3,2,1] 递减; 第 5 条失败尝试 params[0]==0 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_PEND, sem), 5, 5, EXIT);
    for (i = 0; i < 4; i++) {
        idx = TraceScnIndex(frames, frameCnt, SEM_PEND, sem, i);
        ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[0], prePendCount[i], frames[idx].params[0], EXIT);
    }
    idx = TraceScnIndex(frames, frameCnt, SEM_PEND, sem, 4);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], 0, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], LOS_NO_WAIT, frames[idx].params[1], EXIT);

    /* 5-4 有效帧总数==10(CREATE 1+POST 4+PEND 5)且帧序子序列单调 */
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 10, 10, EXIT);

EXIT:
    (VOID)LOS_SemDelete(sem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace036(VOID)
{
    TEST_ADD_CASE("ItLosTrace036", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
