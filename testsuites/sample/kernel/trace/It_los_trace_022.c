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
 * @tc.name      ItLosTrace022
 * @tc.desc      多会话：reset 后第二遍起停仍配对。
 * @tc.coverage scenario: 多会话审计可重复 + reset 清空无残留(原 ItLosTrace007（旧编号）未验证项, 该用例已于 20261130 归并裁撤)
 */

/* 用例简要描述: 多会话配对审计：LOS_TraceReset 清空后第二遍起停旅程（对象数做等价类变化）配对仍成立，且无第一遍残留帧——两遍审计结论一致、多会话可重复
 * 1) 归一(mask=SEM|QUE 0xA00);
 * 2) 第一遍旅程: 创建 sem+queue 各 1→使用(Pend/Post、Write/Read)→全删→Stop→遍历断言两族 CREATE==有效 DELETE==1;
 * 3) Reset(清空帧区与 lite 环)→Start;
 * 4) 第二遍旅程(等价类变化: 2 信号量+1 队列)→使用→全删→Stop→遍历;
 * 5) 断言: 第二遍 SEM_CREATE==2、QUEUE_CREATE==1 与各自有效 DELETE 相等;
 *    第二遍帧区无第一遍残留(identity 属第一遍对象的帧不存在);
 * 6) 清理: 恢复默认 mask 0x60→Start。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 q1 = (UINT32)-1;
    UINT32 s1 = (UINT32)-1;
    UINT32 s2 = (UINT32)-1;
    UINT32 s3 = (UINT32)-1;
    UINT32 q2 = (UINT32)-1;
    UINT32 msg = 0xA5;
    UINT32 rbuf = 0;
    UINT32 rsize;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 归一 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG | TRACE_QUE_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 第一遍旅程(sem+queue 各 1) */
    ret = LOS_SemCreate(1, &s1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn022a", 2, &q1, 0, 4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(s1, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPost(s1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(q1, &msg, sizeof(UINT32), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    rsize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(q1, &rbuf, &rsize, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(s1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(q1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();

    /* 第一遍配对断言 */
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, s1), 1, s1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_DELETE, s1), 1, s1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, q1), 1, q1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_DELETE, q1), 1, q1, EXIT);

    /* 步骤3: Reset 清空(帧区与 lite 环)→重开窗 */
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 第二遍旅程(等价类变化: 2 信号量+1 队列) */
    ret = LOS_SemCreate(1, &s2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(1, &s3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn022b", 2, &q2, 0, 4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(s2, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPost(s3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(q2, &msg, sizeof(UINT32), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    rsize = sizeof(UINT32);
    ret = LOS_QueueReadCopy(q2, &rbuf, &rsize, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(s2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(s3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(q2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();

    /* 步骤5: 第二遍审计断言 */
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 第二遍两族配对率 100%(SEM_CREATE==2/QUEUE_CREATE==1 与有效 DELETE 相等) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_CREATE, TRACE_SCN_ID_ANY), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_DELETE, TRACE_SCN_ID_ANY), 1, 1, EXIT);

    /* 5-2 第二遍帧区无第一遍残留: identity 属第一遍对象(s1/q1)的任何帧不存在 */
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == 0) {
            continue;
        }
        ICUNIT_GOTO_NOT_EQUAL(frames[i].identity, s1, frames[i].identity, EXIT);
        ICUNIT_GOTO_NOT_EQUAL(frames[i].identity, q1, frames[i].identity, EXIT);
    }

EXIT:
    (VOID)LOS_SemDelete(s1);
    (VOID)LOS_QueueDelete(q1);
    (VOID)LOS_SemDelete(s2);
    (VOID)LOS_SemDelete(s3);
    (VOID)LOS_QueueDelete(q2);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace022(VOID)
{
    TEST_ADD_CASE("ItLosTrace022", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
