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
 * @tc.name      ItLosTrace063
 * @tc.desc      stop 后负向：停后用户事件不入窗。
 * @tc.coverage branch: g_enableTrace=FALSE 后 hook 静默拒绝(ItLosTrace004 补差)
 */

/* 用例简要描述: stop 后负向：LOS_TraceStop 之后发出的 LOS_TRACE_EASY 用户事件静默不入窗，窗内仅保留停前事件；STOPED 态 dump/遍历正常不异常；清理后 OsTraceIsEnable()==TRUE（不残留 STOPED 影响后续用例）
 * 1) 归一(默认 mask)+清窗;
 * 2) EASY(0xA, MARK_A)(停前事件)→LOS_TraceStop()→EASY(0xB, MARK_B)(停后事件);
 * 3) LOS_TraceRecordDump(FALSE)+遍历: 用户帧恰 1 条且 identity==MARK_A(eventType==0xFFFFFFFA);
 *    不存在 eventType==0xFFFFFFFB 或 identity==MARK_B 的帧(g_enableTrace=FALSE 静默拒绝);
 * 4) 清理: 恢复 Start(回 STARTED), 断言 OsTraceIsEnable()==TRUE。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 归一+清窗 */
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 停前事件→Stop→停后事件 */
    LOS_TRACE_EASY(0xA, 0xA11); /* 0xA: 停前事件 */
    LOS_TraceStop();
    LOS_TRACE_EASY(0xB, 0xB22); /* 0xB: 停后事件(应被静默拒绝) */

    /* 步骤3: dump+遍历 */
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0xA, 0xA11, 0), -1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0xB, 0xB22), 0, 0, EXIT);
    { /* 用户型值域(>=0xFFFFFFF0)全量恰 1 条(停后事件不入窗) */
        UINT32 userTotal = 0;
        for (i = 0; i < frameCnt; i++) {
            if (frames[i].eventType >= TRACE_USER_DEFAULT_FLAG) {
                userTotal++;
            }
        }
        ICUNIT_GOTO_EQUAL(userTotal, 1, userTotal, EXIT);
    }

EXIT:
    /* 步骤4: 清理——恢复 STARTED(不残留 STOPED 影响后续用例) */
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    ret = LOS_TraceStart();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(OsTraceIsEnable(), TRUE, 0);
    return LOS_OK;
}

VOID ItLosTrace063(VOID)
{
    TEST_ADD_CASE("ItLosTrace063", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
