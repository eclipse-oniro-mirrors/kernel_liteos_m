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
 * @tc.name      ItLosTrace030
 * @tc.desc      多会话 reset 重审：第二遍审计仍配对。
 * @tc.coverage scenario: reset 清窗后第二遍完整审计成立+帧新鲜度(eventCount 全部大于第一遍最大值)
 */

/* 用例简要描述: 多会话 reset 重审：LOS_TraceReset 清帧后第二遍完整审计（开窗→负载→封窗→配对）仍成立——帧区清零无第一遍残留（空槽校验）、第二遍帧向量恰等于设计值、帧 eventCount 全部大于第一遍最大值（帧新鲜度，EVENT_COUNT=y 依赖）
 * 1) mask=MEM 开窗(b0);
 * 2) 第一遍: MemInit(P)(基线 b1)+负载 Alloc×3+Free×3→Stop→遍历 V1(配对成立), 记录最大 eventCount c1;
 * 3) Reset;
 * 4) 第二遍: stop→start(新基线 b0')+同负载 Alloc×3+Free×3→Stop→遍历 V2;
 * 5) 断言: V2 配对 3/3; V2 非空帧 eventCount 全部>c1(无旧帧混入)+帧区存在 eventType==0 空槽(清零核实);
 * 6) 清理(DeInit 在清理段完成)。 */

static UINT8 g_scn030Pool[0x1000] __attribute__((aligned(8)));

static UINT32 Scn030BalancedLoad(VOID)
{
    VOID *p[3]; /* 3: 与设计负载量一致 */
    UINT32 i;
    UINT32 ret = LOS_OK;

    for (i = 0; i < 3; i++) {
        p[i] = LOS_MemAlloc(g_scn030Pool, 32); /* 32: 小块负载 */
        if (p[i] == NULL) {
            return LOS_NOK;
        }
    }
    for (i = 0; i < 3; i++) {
        if (LOS_MemFree(g_scn030Pool, p[i]) != LOS_OK) {
            return LOS_NOK;
        }
    }
    return ret;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 maxEventCount = 0;
    UINT32 emptySlot = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 开窗 */
    LOS_TraceEventMaskSet(TRACE_MEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 第一遍审计 */
    ret = LOS_MemInit(g_scn030Pool, sizeof(g_scn030Pool));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = Scn030BalancedLoad();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    /* V1 配对成立 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn030Pool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_scn030Pool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn030Pool), 1, 1, EXIT);
#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType != 0 && frames[i].eventCount > maxEventCount) {
            maxEventCount = frames[i].eventCount;
        }
    }
#endif

    /* 步骤3: Reset 清窗 */
    LOS_TraceReset();

    /* 步骤4: 第二遍审计(新基线+同负载) */
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = Scn030BalancedLoad();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 V2 与 V1 同构: ALLOC==FREE==3, 新系统基线恰 1(P 不再 init 故 P 基线不再现) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_ALLOC, (UINTPTR)g_scn030Pool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_FREE, (UINTPTR)g_scn030Pool), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, (UINTPTR)m_aucSysMem0), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MEM_INFO, (UINTPTR)g_scn030Pool), 0, 0, EXIT);

#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
    /* 5-2 帧新鲜度: V2 非空帧 eventCount 全部 > 第一遍最大值(无旧帧混入) */
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType != 0) {
            ICUNIT_GOTO_EQUAL(frames[i].eventCount > maxEventCount, TRUE, frames[i].eventCount, EXIT);
        }
    }
#endif
    /* 5-3 清零核实: 第二遍帧数(7) < 容量, 存在 eventType==0 空槽 */
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == 0) {
            emptySlot++;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(emptySlot, 0, emptySlot, EXIT);

EXIT:
    (VOID)LOS_MemDeInit(g_scn030Pool);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace030(VOID)
{
    TEST_ADD_CASE("ItLosTrace030", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
