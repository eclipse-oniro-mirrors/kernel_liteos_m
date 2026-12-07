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
 * 2. Redistributions in binary form must reproduce the copyright notice, this list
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
 * @tc.name      ItLosTrace059
 * @tc.desc      用户事件掩码门控：默认 mask 放行/零 mask 静默。
 * @tc.coverage branch: TRACE_USER_DEFAULT_FLAG 与模块 flag 全重叠——任意非零 mask 放行, 仅 0 静默
 */

/* 用例简要描述: 用户事件掩码门控：默认 mask 0x60（未显式开用户门控）下用户事件仍入窗；LOS_TraceEventMaskSet(0) 后用户事件静默不入窗、无报错不崩溃（门控语义的特征化用例——与直觉相左的源码口径固化，防后续重构无感知改变）
 * 1) 阶段一: mask=默认 0x60(不显式开用户门控)→Reset→EASY(0x8)→Stop→遍历: 用户帧恰 1 条
 *    (0xFFFFFFF0 与 0x60 位重叠——默认掩码下用户事件即被记录, TP6 正路径);
 * 2) 阶段二: Start→MaskSet(0)→Reset→EASY(0x9)→Stop→遍历: 用户帧 0 条、无报错不崩溃
 *    (mask 经 EVENT_MASK 归零后门控静默, TP7 负向); 窗内全零(内核类同静默);
 * 3) 清理: 恢复默认掩码并 Start。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 阶段一: 默认 mask 0x60 下用户事件入窗 */
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TRACE_EASY(0x8, 0x99); /* 0x8: 阶段一型号 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x8, 0x99, 0), -1, 0, EXIT);

    /* 阶段二: mask=0 后用户事件静默(无报错不崩溃) */
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceEventMaskSet(0); /* 零掩码——唯一静默用户事件的取值 */
    LOS_TraceReset();
    ret = LOS_TraceStart(); /* mask=0 下重启(无基线帧——全类被滤) */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TRACE_EASY(0x9, 0x9A); /* 0x9: 阶段二型号 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x9, 0x9A), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 0, 0, EXIT); /* 全类静默(零帧窗口) */

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace059(VOID)
{
    TEST_ADD_CASE("ItLosTrace059", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
