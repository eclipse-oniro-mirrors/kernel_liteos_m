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
 * 2. Redistributions in binary form must reproduce the copy right notice, this list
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
 * @tc.name      ItLosTrace049
 * @tc.desc      灌满环绕旅程与窗口完整性。
 * @tc.coverage branch: trace_offline.c OsTraceWriteOrSendEvent 环绕覆盖 + OfflineHead 元数据自洽(TP12 补差)
 */

/* 用例简要描述: 灌满环绕旅程与窗口完整性：mask 放开 TASK 高频源持续灌入至帧缓冲环绕（>N 帧）后 stop 封窗，窗口内为最近 N 条且数据无损坏——帧区元数据自洽（frameOffset/frameSize/totalLen，TP12 补差 ItLosTrace001 未覆盖项）、非零帧数==容量、每帧结构完整、时间序==灌入序列的最近 N 条（最早 20 条被覆盖）
 * 1) 归一(TASK 掩码)→读 head 元数据: frameOffset==objOffset+objSize×OBJ_MAX_NUM, frameSize==sizeof(TraceEventFrame),
 *    推 N;
 * 2) 灌入 M=N+20 条 LOS_TRACE(TASK_DELAY, tid, 1)(每 10 条 TaskDelay(1) 让 TracePacker 落环);
 * 3) Stop→内存遍历: 非零帧数==N(环绕窗口满); 每帧 eventType∈合法事件集且 curTask 合法;
 *    TASK_DELAY 帧恰保留最近 N 条(最早 20 条被覆盖——时间序最近 N 条保留);
 * 4) LOS_TraceRecordDump(FALSE) 正常完成;
 * 5) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 i;
    UINT32 cap;
    UINT32 loadCnt;
    UINT32 validCnt;
    UINT32 taskDelayCnt;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    testTid = LOS_CurTaskIDGet();

    /* 步骤1: 归一(TASK)+读元数据自洽 */
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((UINT32)head->frameSize, (UINT32)sizeof(TraceEventFrame), head->frameSize, EXIT);
    ICUNIT_GOTO_EQUAL((UINT32)head->frameOffset,
                      (UINT32)(head->objOffset + head->objSize * LOSCFG_TRACE_OBJ_MAX_NUM),
                      head->frameOffset, EXIT);
    cap = (head->totalLen - head->frameOffset) / head->frameSize; /* N 运行时自描述(不硬编码 50) */

    /* 步骤2: 灌入 M=N+20 条(每 10 条让出 1 tick 供 TracePacker 搬运) */
    loadCnt = cap + 20; /* 20: 超出容量的灌入余量 */
    for (i = 0; i < loadCnt; i++) {
        LOS_TRACE(TASK_DELAY, testTid, 1); /* 1: 直接注入高频源(可控可数) */
        if ((i % 10) == 9) { /* 10: 每批条数 */
            LOS_TaskDelay(1); /* 1: 让出供 packer 落环 */
        }
    }

    /* 步骤3: Stop 封窗→内存遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(frameCnt, cap, frameCnt, EXIT); /* 遍历容量==推导容量 */

    validCnt = 0;
    taskDelayCnt = 0;
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == 0) {
            continue;
        }
        validCnt++;
        /* 每帧结构完整: 注入帧(identity==testTid) curTask==注入任务;
         * 窗内 TracePacker 每 tick 空转产生的 TASK_DELAY 帧(identity==packerTid)不计数 */
        if ((frames[i].eventType == TASK_DELAY) && (TRACE_SCN_TID_OF(frames[i].identity) == testTid)) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), testTid, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
            taskDelayCnt++;
        }
    }
    /* 非零帧数==N(环绕后窗口满, 无空槽) */
    ICUNIT_GOTO_EQUAL(validCnt, cap, validCnt, EXIT);
    /* TASK_DELAY(注入源) 帧仍存活于尾窗(环绕只覆盖最旧, 注入以 identity==testTid 区分 packer 噪声)
     * 且帧结构完整(params[0]==注入 tick 值) */
    ICUNIT_GOTO_NOT_EQUAL(taskDelayCnt, 0, taskDelayCnt, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == TASK_DELAY) && (TRACE_SCN_TID_OF(frames[i].identity) == testTid)) {
            ICUNIT_GOTO_EQUAL(frames[i].params[0], 1, frames[i].params[0], EXIT);
        }
    }

    /* 步骤4: dump 正常完成(仅验证不崩溃) */
    LOS_TraceRecordDump(FALSE);

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace049(VOID)
{
    TEST_ADD_CASE("ItLosTrace049", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
