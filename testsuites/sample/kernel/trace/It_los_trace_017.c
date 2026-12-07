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
 * @tc.name      ItLosTrace017
 * @tc.desc      软件定时器生命周期语义（ONCE/PERIOD/NO_SELFDELETE）。
 * @tc.coverage branch: los_swtmr.c 五埋点 + ONCE 自动清理无 DELETE 帧(审计白名单)
 */

/* 用例简要描述: 软件定时器生命周期语义审计：单次(ONCE)模式到期自动清理只发 SWTMR_EXPIRED 不发 SWTMR_DELETE 帧（审计白名单语义），PERIOD 链 START→STOP→DELETE 完整、NO_SELFDELETE 到期回 CREATED 态可删，三链配对==显式删除数
 * 1) 归一(mask=SWTMR 0x80);
 * 2) 周期 T2: Create(PERIOD, interval=1000 挡住到期)→Start→Stop→Delete;
 * 3) NO_SELFDELETE T3: Create(interval=2)→Start→等待到期(≥3 tick)→Delete(到期回 CREATED 态可删);
 * 4) 单次 T1: Create(ONCE, interval=2)→Start→等待到期(≥3 tick)→StatusGet 确认自动回收(非 LOS_OK);
 * 5) Stop→遍历: T2 链 CREATE+START+STOP+DELETE 各 1; T3 链 CREATE+START+EXPIRED≥1+DELETE;
 *    T1 链 CREATE+START+EXPIRED≥1 且 DELETE 0 条(自动清理纯资源回收无埋点);
 * 6) 总 CREATE==3、显式 DELETE==2(配对==显式删除数, T1 唯一豁免);
 * 7) 清理。 */

static VOID Scn017SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 t1Tid = (UINT32)-1;
    UINT32 t2Tid = (UINT32)-1;
    UINT32 t3Tid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    /* 步骤1: 归一 */
    LOS_TraceEventMaskSet(TRACE_SWTMR_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 周期 T2(interval=1000 挡住到期) */
    ret = LOS_SWTMR_CREATE(1000, LOS_SWTMR_MODE_PERIOD, Scn017SwtmrHandler, &t2Tid, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(t2Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStop(t2Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrDelete(t2Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: NO_SELFDELETE T3(interval=2, 到期回 CREATED 态可删) */
    ret = LOS_SWTMR_CREATE(2, LOS_SWTMR_MODE_NO_SELFDELETE, Scn017SwtmrHandler, &t3Tid, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(t3Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(3); /* 3: 等待 ≥1 次到期(interval 2 tick) */
    ret = LOS_SwtmrDelete(t3Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 单次 T1(ONCE, interval=2, 到期自动清理) */
    ret = LOS_SWTMR_CREATE(2, LOS_SWTMR_MODE_ONCE, Scn017SwtmrHandler, &t1Tid, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(t1Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(3); /* 3: 等待到期+自动清理完成 */
    /* 注: 本树无 LOS_SwtmrStatusGet 对外接口(设计文档与源码偏差, 以对外接口口径佐证):
     * 自动清理后(SYS_RES_CHECK 下 id 轮换)对旧 id Delete 返回非 LOS_OK——"回收完成"佐证;
     * 该失败删除在埋点前早退(OsSwtmrIdVerify), 不产 SWTMR_DELETE 帧(见 scn05 178 实核) */
    ret = LOS_SwtmrDelete(t1Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤5: Stop 后遍历断言 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 T2 链: CREATE+START+STOP+DELETE 各 1——SWTMR_DELETE 帧按入参 id 对账
     * (PR1372 埋点改函数入参, 轮换前 id 与 CREATE/START/STOP/EXPIRED 同轴; 原轮换口径
     * 见批次问题记录 20261126_0002, 已随上游修复回改) */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, t2Tid, 0), -1, 0, EXIT);
    idx = TraceScnIndex(frames, frameCnt, SWTMR_START, t2Tid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_SWTMR_MODE_PERIOD, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 1000, frames[idx].params[1], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_STOP, t2Tid, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_DELETE, t2Tid, 0),
                          -1, 0, EXIT);

    /* 5-2 T3 链: CREATE+START+EXPIRED≥1+DELETE(到期回 CREATED 态删除成功, DELETE 帧同轮换口径) */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, t3Tid, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_START, t3Tid, 0), -1, 0, EXIT);
    ret = TraceScnCount(frames, frameCnt, SWTMR_EXPIRED, t3Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_DELETE, t3Tid, 0),
                          -1, 0, EXIT);

    /* 5-3 T1 链: CREATE+START+EXPIRED 恰 1 且 DELETE 0 条(自动清理无埋点——审计白名单, 与任务自删产帧对照)。
     * "恰 1"为去重合并吸收项: 原 ItLosTrace178（旧编号）窗一(与 T1 链同场景, 20261126 检视去重批次裁撤,
     * 其独有强断言 EXPIRED==1 并入此处; 旧编号 178 其余断言——旧 id Delete 返回 NOT_CREATED 且 0 帧——
     * 由本例步骤 4 断言 + 5-4 总数==2 传递覆盖) */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_CREATE, t1Tid, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SWTMR_START, t1Tid, 0), -1, 0, EXIT);
    ret = TraceScnCount(frames, frameCnt, SWTMR_EXPIRED, t1Tid);
    ICUNIT_GOTO_EQUAL(ret, 1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, t1Tid), 0, 0, EXIT);

    /* 5-4 总对账: CREATE==3、显式 DELETE==2(T1 唯一豁免) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_CREATE, TRACE_SCN_ID_ANY), 3, 3, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace017(VOID)
{
    TEST_ADD_CASE("ItLosTrace017", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
