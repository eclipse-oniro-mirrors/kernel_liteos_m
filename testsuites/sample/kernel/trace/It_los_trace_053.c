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
 * @tc.name      ItLosTrace053
 * @tc.desc      stop 封窗同步 flush 与帧稳定。
 * @tc.coverage branch: LOS_TraceStop 锁外 OsTraceFlush 同步搬空 lite 环 + STOPED 态 dump 门禁(补差)
 */

/* 用例简要描述: stop 封窗同步 flush 与帧稳定：不等 TracePacker 周期立即 stop，lite 环残留全部同步落环（帧数 ≥ 灌入数），三次遍历帧内容逐帧完全一致（stop 后失能无新事件、packer 空转、帧稳定可重复取证）；STARTED 态 dump 被拒不崩溃（TP11 补差 ItLosTrace004）
 * 1) 归一(TASK 掩码)→STARTED 态直接 LOS_TraceRecordDump(FALSE)(运行中 dump 拒绝路径再触发, 须不 fault);
 * 2) 紧密灌入 K=20 条(不让出, lite 环残留)→立即 Stop(不等 packer 周期);
 * 3) 遍历一: 非零帧数>=20(lite 环残留全部由 Stop 的同步 flush 落环——封窗完整性);
 * 4) 立即二次遍历逐帧快照比对 + 间隔 5 tick 第三次遍历比对: 三次完全一致(帧稳定);
 * 5) dump 重复输出不崩溃;
 * 6) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 i;
    UINT32 round;
    UINT32 cap;
    static UINT32 snapA[64]; /* 64: 帧容量上限快照(eventType+curTask+params 摘要) */
    static UINT32 snapB[64];
    UINT32 snapCnt;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    testTid = LOS_CurTaskIDGet();

    /* 步骤1: 归一(TASK)→STARTED 态 dump(拒绝路径, 不 fault) */
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceRecordDump(FALSE); /* 非 STOPED 态: TRACE_ERROR 拒绝, 须不崩溃 */

    /* 步骤2: 紧密灌入 K=20 条后立即 Stop(不等 packer 周期) */
    for (i = 0; i < 20; i++) { /* 20: K 条灌入 */
        LOS_TRACE(TASK_DELAY, testTid, 1); /* 1: 直接注入 */
    }
    LOS_TraceStop();

    /* 步骤3: 遍历一(Stop 内同步 flush 已搬空 lite 环) */
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    cap = frameCnt;
    {
        UINT32 valid = 0;
        for (i = 0; i < frameCnt; i++) {
            if (frames[i].eventType != 0) {
                valid++;
            }
        }
        ICUNIT_GOTO_EQUAL(valid >= 20, TRUE, valid, EXIT); /* lite 残留全部落环 */
        snapCnt = valid;
        /* 快照: eventType/curTask/identity/params 摘要 */
        for (i = 0; i < frameCnt && i < 64; i++) {
            snapA[i] = frames[i].eventType ^ (frames[i].curTask << 8) ^ ((UINT32)frames[i].identity << 16) ^
                       frames[i].params[0];
        }
    }

    /* 步骤4: 二次遍历逐帧比对 + 间隔 5 tick 三次遍历比对(帧稳定) */
    for (round = 0; round < 2; round++) { /* 2: 二/三次遍历 */
        if (round == 1) {
            LOS_TaskDelay(5); /* 5: 间隔若干 tick 再验 */
        }
        head = LOS_TraceRecordGet();
        ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
        frames = TraceScnFrames(head, &frameCnt);
        ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
        ICUNIT_GOTO_EQUAL(frameCnt, cap, frameCnt, EXIT);
        for (i = 0; i < frameCnt && i < 64; i++) {
            snapB[i] = frames[i].eventType ^ (frames[i].curTask << 8) ^ ((UINT32)frames[i].identity << 16) ^
                       frames[i].params[0];
            ICUNIT_GOTO_EQUAL(snapB[i], snapA[i], i, EXIT); /* 逐帧快照一致 */
        }
        LOS_TraceRecordDump(FALSE); /* dump 重复输出(兜底 flush 无新增, 稳定) */
    }
    (VOID)snapCnt;

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace053(VOID)
{
    TEST_ADD_CASE("ItLosTrace053", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
