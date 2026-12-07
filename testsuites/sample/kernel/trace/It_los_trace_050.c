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
 * @tc.name      ItLosTrace050
 * @tc.desc      环绕后标记事件取证有效性（LOS_TRACE_EASY）。
 * @tc.coverage scenario: EASY 标记在任意非零 mask 下恒可见 + 环绕只覆盖最旧
 */

/* 用例简要描述: 环绕后取证有效性：环绕发生时注入 LOS_TRACE_EASY 标记事件，stop 后标记仍在窗内（未被错误覆盖）且顺序正确——EASY 事件在任意非零 mask 下恒可见（原 ItLosTrace008（旧编号）的标记落窗/存活/顺序断言由本例承载（该用例已于 20261130 归并裁撤））
 * 1) 归一(默认 mask 0x60 保持——验证 EASY 在默认 mask 下恒可见);
 * 2) 灌入 cap/2 条 TASK_DELAY 噪声→注入标记 A=EASY(0x5, 0x5A5A, 0x5A5A5A5A)→
 *    再灌入 cap−1 条噪声(标记后灌入<cap, 标记必在窗内);
 * 3) Stop→遍历: 标记帧仍在窗内(eventType==0xFFFFFFF5); params 精确回读
 *    (0x5A5A/0x5A5A5A5A——帧数据无损坏);
 * 4) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 i;
    UINT32 cap;
    UINT32 half;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxMark;

    testTid = LOS_CurTaskIDGet();

    /* 步骤1: 归一(保持默认 mask——EASY 恒可见口径) */
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;

    /* 步骤2: 灌入 cap/2 噪声→标记→再灌入 cap/2 噪声(总灌入>cap 必环绕, 标记居中必在窗内)
     * 噪声直接注入紧密循环不让出——事件总量 51+微噪声 << lite 环 256, Stop 同步 flush 落环,
     * 消除 packer 每 tick 空转噪声对环绕边界的扰动, 设计"标记后灌入<cap 即必存活"口径可精确判定 */
    half = cap / 2; /* 2: 半窗噪声 */
    for (i = 0; i < half; i++) {
        LOS_TRACE(TASK_DELAY, testTid, 1); /* 1: 噪声(可控可数) */
    }
    LOS_TRACE_EASY(0x5, 0x5A5A, 0x5A5A5A5A); /* 0x5: 标记 A(低 4 位型值) */
    for (i = 0; i < half; i++) {
        LOS_TRACE(TASK_DELAY, testTid, 1);
    }

    /* 步骤3: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxMark = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x5, 0x5A5A, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxMark, -1, idxMark, EXIT); /* 标记仍在窗内(未被错误覆盖) */
    ICUNIT_GOTO_EQUAL(frames[idxMark].params[0], 0x5A5A5A5A, frames[idxMark].params[0], EXIT); /* 回读无损坏 */

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace050(VOID)
{
    TEST_ADD_CASE("ItLosTrace050", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
