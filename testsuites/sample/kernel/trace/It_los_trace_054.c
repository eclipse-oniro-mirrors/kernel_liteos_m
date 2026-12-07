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
 * @tc.name      ItLosTrace054
 * @tc.desc      崩溃邻域取证（边界用户故事）。
 * @tc.coverage scenario: 故障标记序列紧急封窗后邻域完整在窗, dump 可重复读取
 */

/* 用例简要描述: 崩溃邻域取证（边界用户故事）：负载运行至接近环绕时注入故障标记序列后紧急 stop 封窗（模拟故障时刻停摆），故障标记及其前邻域帧完整在窗、封窗后窗口只读稳定（模拟断电/崩溃前取证语义——dump 可重复读取且数据一致）
 * 1) 归一(默认 mask 0x60, 用户默认配置视角);
 * 2) 灌入 cap−5 条 TASK_DELAY 负载(接近环绕);
 * 3) 连续注入故障标记序列 LOS_TRACE_EASY(0xF1, 0xDEAD)×3(故障前邻域标记);
 * 4) 紧急 Stop 封窗(不再有任何事件写入——模拟故障后停摆);
 * 5) 遍历: 3 条标记全部在窗且 eventCount 连续递增(邻域完整), 标记前有负载帧(邻域未丢失);
 * 6) 再 dump/遍历: 数据与步骤 5 一致(取证可重复读取);
 * 7) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 i;
    UINT32 cap;
    UINT32 markCnt = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    testTid = LOS_CurTaskIDGet();

    /* 步骤1: 归一(默认 mask, 用户默认配置视角) */
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;

    /* 步骤2: 灌入接近环绕的负载(cap−5 条, 紧密循环) */
    for (i = 0; i < cap - 5; i++) { /* cap-5: 预留标记位 */
        LOS_TRACE(TASK_DELAY, testTid, 1); /* 1: 直接注入负载 */
    }

    /* 步骤3: 故障标记序列×3 */
    for (i = 0; i < 3; i++) { /* 3: 标记条数 */
        LOS_TRACE_EASY(0xF1, 0xDEAD); /* 0xF1: 故障标记(低 4 位型值 0x1) */
    }

    /* 步骤4: 紧急封窗(模拟故障停摆: 此后零事件写入) */
    LOS_TraceStop();

    /* 步骤5: 遍历(取证) */
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    /* 5-1 3 条标记全部在窗且 eventCount 连续递增(邻域完整) */
    markCnt = TraceScnCount(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x1, 0xDEAD);
    ICUNIT_GOTO_EQUAL(markCnt, 3, markCnt, EXIT);
    {
        UINT32 order[3]; /* 3: 标记物理下标 */
        UINT32 k;
        UINT32 hits = 0;
        for (i = 0; (i < frameCnt) && (hits < 3); i++) {
            if ((frames[i].eventType == (TRACE_USER_DEFAULT_FLAG | 0x1)) && (TRACE_SCN_TID_OF(frames[i].identity) == 0xDEAD)) {
                order[hits++] = i;
            }
        }
        for (k = 1; k < hits; k++) { /* 1: 相邻标记序 */
            ICUNIT_GOTO_EQUAL(frames[order[k]].eventCount - frames[order[k - 1]].eventCount, 1, k, EXIT);
        }
    }
    /* 5-2 标记前邻域帧在窗(最后一条标记前存在负载帧, 邻域未丢失) */
    {
        UINT32 hasLoadBefore = 0;
        INT32 lastMark = -1;
        for (i = 0; i < frameCnt; i++) {
            if ((frames[i].eventType == (TRACE_USER_DEFAULT_FLAG | 0x1)) && (TRACE_SCN_TID_OF(frames[i].identity) == 0xDEAD)) {
                lastMark = (INT32)i;
            }
        }
        ICUNIT_GOTO_NOT_EQUAL(lastMark, -1, lastMark, EXIT);
        for (i = 0; i < (UINT32)lastMark; i++) {
            if ((frames[i].eventType == TASK_DELAY) && (TRACE_SCN_TID_OF(frames[i].identity) == testTid)) {
                hasLoadBefore = 1;
                break;
            }
        }
        ICUNIT_GOTO_EQUAL(hasLoadBefore, 1, hasLoadBefore, EXIT);
    }

    /* 步骤6: 再次 dump/遍历(取证可重复读取, 数据一致) */
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x1, 0xDEAD), 3, 3, EXIT);

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace054(VOID)
{
    TEST_ADD_CASE("ItLosTrace054", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
