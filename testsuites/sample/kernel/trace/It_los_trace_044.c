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
 * @tc.name      ItLosTrace044
 * @tc.desc      SWTMR 周期模式 START→N×EXPIRED→STOP 静默链。
 * @tc.coverage branch: los_swtmr.c START 帧参数=创建参数 + 周期到期重挂 + STOP 后静默
 */

/* 用例简要描述: SWTMR 周期模式时序链：START 帧参数=创建参数（mode/interval），N=3 个到期窗恰 3 条 EXPIRED（间隔≈interval tick、hwiActive=1 tick 上下文），STOP 帧后 0 条 EXPIRED（停后不再到期），帧序整链 CREATE→START→EXPIRED×3→STOP 可重建
 * 1) mask=0xA0; 创建周期定时器(interval=3)并 Start;
 * 2) delay(3*3+1) N=3 到期窗;
 * 3) Stop→delay(3) 静默窗;
 * 4) Stop trace→遍历: CREATE+START 各恰 1(START params==(PERIOD, 3));
 *    EXPIRED 恰 3 条(相邻 curTime 间隔≈interval); STOP 恰 1 且其后 0 条 EXPIRED;
 *    帧序 CREATE<START<EXPIRED×3<STOP;
 * 5) 清理。 */

static VOID Scn044SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxCreate, idxStart, idxStop;
    INT32 idxExp[3]; /* 3: N 条 EXPIRED */

    /* 步骤1: 归一(0xA0 对齐用户习惯) */
    LOS_TraceEventMaskSet(TRACE_HWI_FLAG | TRACE_SWTMR_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SWTMR_CREATE(3, LOS_SWTMR_MODE_PERIOD, Scn044SwtmrHandler, &swtmrId, 0); /* 3: interval */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: N=3 到期窗 */
    LOS_TaskDelay(3 * 3 + 1); /* 3*3+1: 覆盖 3 次到期 */

    /* 步骤3: 停止+静默窗 */
    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(3); /* 3: 静默窗 */
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: Stop trace 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 CREATE+START 各恰 1, START params==(mode, interval)==创建参数 */
    idxCreate = TraceScnIndex(frames, frameCnt, SWTMR_CREATE, swtmrId, 0);
    idxStart = TraceScnIndex(frames, frameCnt, SWTMR_START, swtmrId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxCreate, -1, idxCreate, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxStart, -1, idxStart, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxStart].params[0], LOS_SWTMR_MODE_PERIOD, frames[idxStart].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxStart].params[1], 3, frames[idxStart].params[1], EXIT);

    /* 4-2 EXPIRED 恰 3 条, 每条 hwiActive==1(tick 异常上下文); 相邻间隔≥1 tick 数量级(curTime 非降) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_EXPIRED, swtmrId), 3, 3, EXIT);
    for (i = 0; i < 3; i++) {
        idxExp[i] = TraceScnIndex(frames, frameCnt, SWTMR_EXPIRED, swtmrId, i);
        ICUNIT_GOTO_NOT_EQUAL(idxExp[i], -1, idxExp[i], EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxExp[i]], 1), TRUE, 0, EXIT);
        if (i > 0) {
            ICUNIT_GOTO_EQUAL(frames[idxExp[i - 1]].curTime < frames[idxExp[i]].curTime, TRUE, i, EXIT);
        }
    }

    /* 4-3 STOP 恰 1 且其后 0 条 EXPIRED(时间窗断言: 停后不再到期); 整链帧序 */
    idxStop = TraceScnIndex(frames, frameCnt, SWTMR_STOP, swtmrId, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxStop, -1, idxStop, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == SWTMR_EXPIRED) && (frames[i].identity == swtmrId) &&
            (TraceScnBefore(&frames[idxStop], &frames[i]) == TRUE)) {
            ICUNIT_GOTO_EQUAL(0, 1, i, EXIT);
        }
    }
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxCreate], &frames[idxStart]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxStart], &frames[idxExp[0]]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxExp[2]], &frames[idxStop]), TRUE, 0, EXIT); /* 2: 末条 EXPIRED */

EXIT:
    (VOID)LOS_SwtmrDelete(swtmrId);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace044(VOID)
{
    TEST_ADD_CASE("ItLosTrace044", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
