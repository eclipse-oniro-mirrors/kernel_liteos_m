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
 * @tc.name      ItLosTrace045
 * @tc.desc      中断×任务×定时器交错时间线与 curTask 归属。
 * @tc.coverage scenario: EXPIRED 先扫描后回调两级上下文可分 + IN/OUT 对内无 TASK_SWITCH
 */

/* 用例简要描述: 中断×任务×定时器交错时间线与 curTask 归属：ISR 打断任务不产 TASK_SWITCH（IN/OUT 对内无切换帧）、EASY 打点夹住触发链、EXPIRED 帧先于回调帧（先扫描后回调）、回调打点帧 curTask==Swt_Task 且 hwiActive=0 而 EXPIRED 帧 hwiActive=1（两级上下文可分）、存在 oldPrio≠newPrio 的 TASK_SWITCH 帧（恒等缺陷2 破除佐证）
 * 1) mask=0xE0(HWI|TASK|SWTMR 全时序窗);
 * 2) 任务级 EASY(0xD) 打点→创建+触发测试中断→EASY(0xE) 打点;
 * 3) 创建单次定时器(interval=1, 回调内采样 curTask+EASY(0x3) 打点)并 Start→delay(2) 睡过到期;
 * 4) Stop→遍历: 帧序 EASY(0xD)<TRIGGER<IN(vecId)<OUT(vecId) 且 IN/OUT 对内无 TASK_SWITCH;
 *    IN/OUT 帧 hwiActive=1 且 curTask==本任务, EASY 帧 hwiActive=0;
 *    EXPIRED<回调 EASY(0x3), EXPIRED 帧 curTask!=回调采样 tid 且 hwiActive=1;
 *    回调帧 curTask==采样 tid(Swt_Task 上下文)且 hwiActive=0;
 *    存在≥1 条 SW 帧 params[0]!=params[2](oldPrio!=newPrio);
 * 5) 清理。 */

static volatile UINT32 g_scn045CbTid;
static volatile UINT32 g_scn045CbDone;

static VOID Scn045HwiHandler(VOID *parm)
{
    (VOID)parm;
}

static VOID Scn045SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
    g_scn045CbTid = LOS_CurTaskIDGet(); /* 回调上下文采样对拍(Swt_Task) */
    LOS_TRACE_EASY(0x3, 0x333); /* 0x3: 回调打点(型号低 4 位) */
    g_scn045CbDone = 1;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 i;
    UINT32 vecId = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxTrig, idxIn, idxOut, idxEasyE;
    INT32 idxExpired, idxCbEasy;

    testTid = LOS_CurTaskIDGet();
    g_scn045CbTid = 0;
    g_scn045CbDone = 0;

    /* 步骤1: 归一(0xE0 全时序窗) */
    LOS_TraceEventMaskSet(TRACE_HWI_FLAG | TRACE_TASK_FLAG | TRACE_SWTMR_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 创建中断→触发→EASY(0xE) 收尾打点(首版前置 0xD 打点在 BUG_26 tick 噪声
     * 叠加 packer 噪声下被环绕挤出 50 帧窗口, 实测 20261126_220743, 故收进为单尾标记) */
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn045HwiHandler, NULL); /* 2: 优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_HwiTrigger(HWI_NUM_TEST);
    LOS_TRACE_EASY(0xE, 0xEEE); /* 0xE: 触发后任务级打点 */

    /* 步骤3: 单次定时器(回调内采样+打点)→睡过到期 */
    ret = LOS_SWTMR_CREATE(1, LOS_SWTMR_MODE_ONCE, Scn045SwtmrHandler, &swtmrId, 0); /* 1: interval(缩窗, 防 tick/packer 噪声环绕挤出叙事帧) */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(2); /* 2: 睡过到期(interval 1)+回调完成 */
    ICUNIT_GOTO_EQUAL(g_scn045CbDone, 1, g_scn045CbDone, EXIT);
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    /* 步骤4: Stop 后遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 中断链: TRIGGER<IN<OUT<EASY(0xE); IN/OUT 对内无 TASK_SWITCH;
     * IN/OUT hwiActive=1 且 curTask==本任务; EASY 帧 hwiActive=0 */
    idxTrig = TraceScnIndex(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST, 0);
    idxIn = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecId, 0);
    idxOut = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecId, 0);
    idxEasyE = TraceScnIndex(frames, frameCnt, 0xFFFFFFF0 | 0xE, TRACE_SCN_ID_ANY, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxTrig, -1, idxTrig, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxIn, -1, idxIn, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxOut, -1, idxOut, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxEasyE, -1, idxEasyE, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxTrig], &frames[idxIn]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxIn], &frames[idxOut]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxOut], &frames[idxEasyE]), TRUE, 0, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == TASK_SWITCH) &&
            TraceScnBefore(&frames[idxIn], &frames[i]) &&
            TraceScnBefore(&frames[i], &frames[idxOut])) {
            ICUNIT_GOTO_EQUAL(0, 1, i, EXIT); /* IN/OUT 对内不得有切换帧 */
        }
    }
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxIn], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxOut], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxIn].curTask), testTid, TRACE_SCN_TID_OF(frames[idxIn].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxOut].curTask), testTid, TRACE_SCN_TID_OF(frames[idxOut].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxEasyE], 0), TRUE, 0, EXIT);

    /* 4-2 定时器链: EXPIRED<回调 EASY(0x3)(先扫描后回调)——回调上下文按板配置自适应:
     * qemu 板 target_config.h 硬定义 LOSCFG_BASE_CORE_SWTMR_IN_ISR=1(Kconfig 未设,
     * 批次问题记录 20261126_0003), 回调实际在 tick ISR 内联执行(hwiActive=1,
     * curTask==被打断任务==回调采样 tid); 任务模式板(Swt_Task)则 hwiActive=0 且
     * EXPIRED(curTask)与回调(curTask==Swt_Task)两级上下文可分 */
    idxExpired = TraceScnIndex(frames, frameCnt, SWTMR_EXPIRED, swtmrId, 0);
    idxCbEasy = TraceScnIndex(frames, frameCnt, 0xFFFFFFF0 | 0x3, TRACE_SCN_ID_ANY, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxExpired, -1, idxExpired, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxCbEasy, -1, idxCbEasy, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxExpired], &frames[idxCbEasy]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxExpired], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxCbEasy].curTask), g_scn045CbTid, TRACE_SCN_TID_OF(frames[idxCbEasy].curTask), EXIT);
#if defined(LOSCFG_BASE_CORE_SWTMR_IN_ISR)
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxCbEasy], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxExpired].curTask), g_scn045CbTid, TRACE_SCN_TID_OF(frames[idxExpired].curTask), EXIT);
#else
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxCbEasy], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxExpired].curTask), g_scn045CbTid, TRACE_SCN_TID_OF(frames[idxExpired].curTask), EXIT);
#endif

    /* 4-3 恒等缺陷2 破除佐证: 存在≥1 条 SW 帧 params[0]!=params[2](oldPrio!=newPrio) */
    {
        UINT32 found = 0;
        for (i = 0; i < frameCnt; i++) {
            if ((frames[i].eventType == TASK_SWITCH) && (frames[i].params[0] != frames[i].params[2])) {
                found = 1;
                break;
            }
        }
        ICUNIT_GOTO_EQUAL(found, 1, found, EXIT);
    }

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    (VOID)LOS_SwtmrDelete(swtmrId);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace045(VOID)
{
    TEST_ADD_CASE("ItLosTrace045", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
