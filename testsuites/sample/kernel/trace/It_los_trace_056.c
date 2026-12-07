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
 * @tc.name      ItLosTrace056
 * @tc.desc      用户埋点旅程基础：N 个用户事件可读且字段正确。
 * @tc.coverage scenario: LOS_TRACE_EASY 帧 eventType/identity/params/paramCount/curTask 逐字段正确
 */

/* 用例简要描述: 用户埋点旅程基础：任务上下文埋 5 个 LOS_TRACE_EASY 用户事件（含参、不同 TYPE）→ Stop → dump/遍历可读，eventType=0xFFFFFFF0|TYPE、identity/params/paramCount/curTask 逐字段正确
 * 20261130 场景包含归并: 原 ItLosTrace008（旧编号）(EASY 基础 stub)经包含分析确认其负载(任务上下文 EASY 发射)与断言(hook 非空)被本例全字段断言覆盖(变参档位另由 ItLosTrace060 承载, 环绕存活由 ItLosTrace050 承载)，该用例裁撤归档于批次目录 去重合并归档/。
 * 1) 归一(显式 USER 掩码=应用埋点开门习惯动作)+清窗; 记录发射任务 tid;
 * 2) 连续发 5 个用户事件 LOS_TRACE_EASY(i, txTid+i*0x100, 0xA0+i, 0xB0+i, 0xC0+i)(i=1..5, 各 3 参);
 * 3) Stop→dump→遍历;
 * 4) 断言: 用户帧恰 5 条, eventType 分别==0xFFFFFFF1..0xFFFFFFF5; 每帧
 *    identity==txTid+i*0x100, params=={0xA0+i,0xB0+i,0xC0+i}, paramCount==3, curTask==txTid;
 * 5) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 txTid;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;
    UINT32 userCnt = 0;

    txTid = LOS_CurTaskIDGet();

    /* 步骤1: 归一(显式 USER 掩码)+清窗 */
    LOS_TraceEventMaskSet(TRACE_USER_DEFAULT_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 任务上下文连发 5 个用户事件(不同 TYPE, 各 3 参) */
    for (i = 1; i <= 5; i++) { /* 5: 事件数, TYPE=1..5 */
        LOS_TRACE_EASY(i, txTid + i * 0x100, 0xA0 + i, 0xB0 + i, 0xC0 + i);
    }

    /* 步骤3: Stop→dump→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 步骤4: 断言 */
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType >= TRACE_USER_DEFAULT_FLAG) {
            userCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(userCnt, 5, userCnt, EXIT); /* 用户帧恰 5 条 */

    for (i = 1; i <= 5; i++) {
        idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | i, txTid + i * 0x100, 0);
        ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[0], 0xA0 + i, frames[idx].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[1], 0xB0 + i, frames[idx].params[1], EXIT);
        ICUNIT_GOTO_EQUAL(frames[idx].params[2], 0xC0 + i, frames[idx].params[2], EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idx].curTask), txTid, TRACE_SCN_TID_OF(frames[idx].curTask), EXIT); /* 任务上下文归属 */
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
        ICUNIT_GOTO_EQUAL((UINT32)frames[idx].core.paramCount, 3, frames[idx].core.paramCount, EXIT); /* 3 参 */
#endif
    }

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace056(VOID)
{
    TEST_ADD_CASE("ItLosTrace056", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
