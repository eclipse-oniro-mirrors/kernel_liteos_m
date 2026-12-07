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
 * @tc.name      ItLosTrace060
 * @tc.desc      LOS_TRACE_EASY 参数封装语义：0/1/3/4 参档位与截断。
 * @tc.coverage branch: OsTraceEnqueue paramCount 截断到 LOSCFG_TRACE_FRAME_MAX_PARAMS + identity 独立域
 */

/* 用例简要描述: LOS_TRACE_EASY 参数封装语义：0/1/3/4 变参四档的 paramCount 与 params 逐位正确——paramCount=0/1/3/3（4 参被 MAX_PARAMS=3 截断）、params 满配不丢、超配 P3 丢弃且 params 未越界写脏、IDENTITY 独立进 identity 域不混入 params、0 参帧 params 全零（打包前 memset）
 * 1) 归一(默认 mask)+清窗;
 * 2) 连发四档: EASY(0x1, ID_A)(0 参)/EASY(0x2, ID_B, P0)(1 参)/
 *    EASY(0x3, ID_C, P0,P1,P2)(3 参满配)/EASY(0x4, ID_D, P0,P1,P2,P3)(4 参超配);
 * 3) Stop→遍历: 四帧齐全(eventType==0xFFFFFFF1..4);
 *    paramCount 分别==0/1/3/3; ID_B 帧 params[0]==P0; ID_C 帧 params[0..2] 满配不丢;
 *    ID_D 帧 params[0..2]=={P0,P1,P2}(P3 丢弃)且 params 未越界写脏(3 槽内无 P3);
 *    四帧 identity 分别==ID_A..ID_D(独立域); 0 参帧 params 全 0;
 * 4) 清理。 */

#define SCN060_P0 0x111
#define SCN060_P1 0x222
#define SCN060_P2 0x333
#define SCN060_P3 0x444
#define SCN060_ID_A 0xD0
#define SCN060_ID_B 0xD1
#define SCN060_ID_C 0xD2
#define SCN060_ID_D 0xD3

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    /* 步骤1: 归一+清窗 */
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 四档变参 */
    LOS_TRACE_EASY(0x1, SCN060_ID_A);                                       /* 0 参 */
    LOS_TRACE_EASY(0x2, SCN060_ID_B, SCN060_P0);                            /* 1 参 */
    LOS_TRACE_EASY(0x3, SCN060_ID_C, SCN060_P0, SCN060_P1, SCN060_P2);      /* 3 参满配 */
    LOS_TRACE_EASY(0x4, SCN060_ID_D, SCN060_P0, SCN060_P1, SCN060_P2, SCN060_P3); /* 4 参超配 */

    /* 步骤3: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 3-1 四帧齐全 */
    idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x1, SCN060_ID_A, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
    ICUNIT_GOTO_EQUAL((UINT32)frames[idx].core.paramCount, 0, frames[idx].core.paramCount, EXIT); /* 0 参档 */
#endif
    for (i = 0; i < LOSCFG_TRACE_FRAME_MAX_PARAMS; i++) {
        ICUNIT_GOTO_EQUAL(frames[idx].params[i], 0, frames[idx].params[i], EXIT); /* 0 参帧 params 全 0 */
    }

    idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x2, SCN060_ID_B, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
    ICUNIT_GOTO_EQUAL((UINT32)frames[idx].core.paramCount, 1, frames[idx].core.paramCount, EXIT); /* 1 参档 */
#endif
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], SCN060_P0, frames[idx].params[0], EXIT);

    idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x3, SCN060_ID_C, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
    ICUNIT_GOTO_EQUAL((UINT32)frames[idx].core.paramCount, 3, frames[idx].core.paramCount, EXIT); /* 3 参满配 */
#endif
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], SCN060_P0, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], SCN060_P1, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], SCN060_P2, frames[idx].params[2], EXIT);

    /* 3-2 4 参超配: paramCount 截断到 3, P3 丢弃且 3 槽内无 P3 残留(未越界写脏) */
    idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x4, SCN060_ID_D, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
    ICUNIT_GOTO_EQUAL((UINT32)frames[idx].core.paramCount, 3, frames[idx].core.paramCount, EXIT);
#endif
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], SCN060_P0, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], SCN060_P1, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[2], SCN060_P2, frames[idx].params[2], EXIT);

    /* 3-3 identity 独立域: 四帧 identity 分别==ID_A..ID_D(不混入 params) */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x1, SCN060_ID_A, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x2, SCN060_ID_B, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x3, SCN060_ID_C, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x4, SCN060_ID_D, 0), -1, 0, EXIT);

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace060(VOID)
{
    TEST_ADD_CASE("ItLosTrace060", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
