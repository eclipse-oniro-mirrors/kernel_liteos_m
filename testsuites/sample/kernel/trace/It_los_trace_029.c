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
 * @tc.name      ItLosTrace029
 * @tc.desc      掩码口径：默认 0x60/十进制陷阱/显式 0x100。
 * @tc.coverage branch: LOS_TraceEventMaskSet(mask & EVENT_MASK) 过滤语义(十进制陷阱具象)
 */

/* 用例简要描述: 掩码口径：默认 0x60 与十进制 100（=0x60）下 MEM 负载+重启 start 均零 MEM 帧（含无基线帧），显式 0x100 后基线+负载帧出现，0x1FF0 全模块下 MEM 类帧同 0x100——十进制陷阱的用户影响在审计场景具象
 * 1) 默认 0x60: Reset→stop→start→系统池 Alloc/Free 负载→stop→遍历: MEM 类帧==0(无基线帧);
 * 2) 十进制陷阱 MaskSet(100)(=0x64→过滤后 0x60): 同负载→MEM 类帧==0;
 * 3) 显式 0x100: 同负载→基线恰 1+ALLOC 恰 1+FREE 恰 1(identity==系统池);
 * 4) 全模块 0x1FF0: 同负载→MEM 类帧计数与 3) 完全一致;
 * 5) 清理: 恢复默认 0x60+STARTED。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    VOID *p = NULL;
    UINT32 phase;

    for (phase = 0; phase < 4; phase++) { /* 4: 四个掩码窗口 */
        OfflineHead *head = NULL;
        TraceEventFrame *frames = NULL;
        UINT32 frameCnt = 0;

        /* 开窗: 依次 默认0x60 / 十进制100 / 显式0x100 / 全模块0x1FF0 */
        if (phase == 0) {
            LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
        } else if (phase == 1) { /* 1: 十进制陷阱窗 */
            LOS_TraceEventMaskSet(100); /* 十进制 100=0x64, 经 EVENT_MASK(0xFFFFFFF0)截幅=0x60 不含 MEM */
        } else if (phase == 2) { /* 2: 显式 MEM 窗 */
            LOS_TraceEventMaskSet(TRACE_MEM_FLAG);
        } else {
            LOS_TraceEventMaskSet(0x1FF0); /* 全模块掩码 */
        }
        LOS_TraceStop();
        LOS_TraceReset();
        ret = LOS_TraceStart();
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

        /* 系统池负载: Alloc+Free 一对 */
        p = LOS_MemAlloc(m_aucSysMem0, 32); /* 32: 系统池小负载 */
        ICUNIT_GOTO_NOT_EQUAL((UINTPTR)p, (UINTPTR)NULL, 0, EXIT);
        ret = LOS_MemFree(m_aucSysMem0, p);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

        LOS_TraceStop();
        head = LOS_TraceRecordGet();
        ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
        frames = TraceScnFrames(head, &frameCnt);
        ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

        if (phase < 2) { /* 2: 前两窗(0x60/十进制 100) MEM 类零帧——含无基线帧 */
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, TRACE_SCN_ID_ANY), 0, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, TRACE_SCN_ID_ANY), 0, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, TRACE_SCN_ID_ANY), 0, 0, EXIT);
        } else { /* 后两窗: 基线恰 1+ALLOC 恰 1+FREE 恰 1(身份==系统池) */
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, (UINTPTR)m_aucSysMem0), 1, 1, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)m_aucSysMem0), 1, 1, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)m_aucSysMem0), 1, 1, EXIT);
        }
    }

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace029(VOID)
{
    TEST_ADD_CASE("ItLosTrace029", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
