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
 * @tc.name      ItLosTrace046
 * @tc.desc      trace_mask 解析陷阱与掩码效果（自动化直调 OsShellCmdTraceSetMask）。
 * @tc.coverage branch: los_trace.c strtoul 基 0 解析(十进制陷阱) + MEM 帧过滤效果
 */

/* 用例简要描述: trace_mask 解析陷阱与掩码效果：十进制输入 100 等于 0x64 不含 MEM（用户以为开了 MEM 实际没开——串讲收尾三问第 3 问的帧级验证），0x 前缀 0x100 才命中 MEM 类；无参恢复默认 0x60 后 MEM 帧再度静默
 * 1) 清场后直调 OsShellCmdTraceSetMask(1, ["100"])——断言返回 LOS_OK(陷阱无声);
 * 2) Start→系统池 Alloc/Free 负载→Stop→遍历: MEM 类帧==0;
 * 3) 直调 OsShellCmdTraceSetMask(1, ["0x100"])→Start→同负载→Stop→遍历:
 *    MEM_ALLOC/MEM_FREE 各恰 1 且 ALLOC 帧 params 对位(pool, ptr, size);
 * 4) 直调 OsShellCmdTraceSetMask(0, NULL) 无参恢复默认→Start→同负载→Stop:
 *    MEM 类帧==0(掩码回到 0x60);
 * 5) 清理: 恢复默认掩码+STARTED。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 phase;
    VOID *p = NULL;
    const CHAR *trapArgv[] = { "100" };      /* 十进制陷阱串 */
    const CHAR *hexArgv[] = { "0x100" };     /* 0x 前缀 MEM */
    static const CHAR *noArgv[] = { NULL };  /* 消除未用告警 */
    (VOID)noArgv;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    for (phase = 0; phase < 3; phase++) { /* 3: 陷阱窗/0x100 窗/无参恢复窗 */
        /* 掩码设置(命令层直调, 模拟用户输入) */
        if (phase == 0) {
            ret = (UINT32)OsShellCmdTraceSetMask(1, trapArgv);
            ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT); /* 十进制陷阱: 命令层无报错(无声) */
        } else if (phase == 1) { /* 1: 0x100 窗 */
            ret = (UINT32)OsShellCmdTraceSetMask(1, hexArgv);
            ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        } else {
            ret = (UINT32)OsShellCmdTraceSetMask(0, NULL); /* 无参恢复默认 0x60 */
            ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        }
        LOS_TraceStop();
        LOS_TraceReset();
        ret = LOS_TraceStart();
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

        /* 系统池负载 */
        p = LOS_MemAlloc(m_aucSysMem0, 32); /* 32: 小负载 */
        ICUNIT_GOTO_NOT_EQUAL((UINTPTR)p, (UINTPTR)NULL, 0, EXIT);
        ret = LOS_MemFree(m_aucSysMem0, p);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

        LOS_TraceStop();
        head = LOS_TraceRecordGet();
        ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
        frames = TraceScnFrames(head, &frameCnt);
        ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

        if (phase == 1) {
            /* 0x100 窗: MEM_ALLOC/MEM_FREE 各恰 1, params 对位(identity==pool, [0]==ptr, [1]==size) */
            idx = TraceScnIndex(frames, frameCnt, MEM_ALLOC, (UINTPTR)m_aucSysMem0, 0);
            ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
            ICUNIT_GOTO_EQUAL(frames[idx].params[0], (UINTPTR)p, frames[idx].params[0], EXIT);
            ICUNIT_GOTO_EQUAL(frames[idx].params[1], 32, frames[idx].params[1], EXIT);
            ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MEM_FREE, (UINTPTR)m_aucSysMem0, 0), -1, 0, EXIT);
            ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MEM_INFO, (UINTPTR)m_aucSysMem0, 0), -1, 0, EXIT);
        } else {
            /* 陷阱窗(100=0x64)/恢复窗(默认 0x60): MEM 类帧==0(含无基线帧) */
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, TRACE_SCN_ID_ANY), 0, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, TRACE_SCN_ID_ANY), 0, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, TRACE_SCN_ID_ANY), 0, 0, EXIT);
        }
    }

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace046(VOID)
{
    TEST_ADD_CASE("ItLosTrace046", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
