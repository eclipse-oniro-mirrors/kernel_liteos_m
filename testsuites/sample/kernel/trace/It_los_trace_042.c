/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * 【BUG 隔离】KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE(见 bug_isolate.h):
 * 【现象】窗一"tick 零噪声帧"断言在 qemu 上按真实 vector(15) 计数必失败——
 *   tick IN/OUT 帧实际穿透默认过滤名单灌入窗口(原版用 OS_TICK_INT_NUM 断言
 *   因 TU 同为 0xff 兜底而空洞通过, 属假绿, 本版修正为真实 vector 断言后揭示缺陷)。
 * 【根因】同 172: los_trace.c TU 的 OS_TICK_INT_NUM=0xff 兜底。
 * 【修复方向】tick(15) 帧被默认名单滤除; 修复后窗一信噪分离断言全部成立。
 * 【恢复方法】修复合入后 bug_isolate.h 宏置 1, 本用例恢复注册常跑。
 * 【关联】批次问题记录 20261126_0001。
 */
#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

/*
 * @tc.name      ItLosTrace042
 * @tc.desc      tick/UART 默认过滤降噪与信噪分离 + mask 0x40 负向静默。
 * @tc.coverage branch: OsTraceHwiFilter 默认名单(真实中断流)+mask 门控(静默≠停摆)
 */

static VOID Scn042HwiHandler(VOID *parm)
{
    (VOID)parm;
    TestHwiClear(HWI_NUM_TEST); /* WS63 TIMER1 level-irq: clear raw intr to avoid PLIC claim re-entry storm */
}

static VOID Scn042SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 i;
    UINT32 vecId = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE;
    UINT32 hwiFrameCnt = 0;
    UINT32 taskFrameCnt = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 窗一: mask=HWI——真实 tick 流降噪验证 */
    ret = TraceScnSessionBegin(TRACE_HWI_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TaskDelay(10); /* 10: 真实 tick 中断流(经 OsIntHandle 产生 IN/OUT 即被默认过滤) */
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn042HwiHandler, NULL); /* 2: 优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestHwiTrigger(HWI_NUM_TEST);
    LOS_TaskDelay(1); /* 1: 等 ISR 派发完成 */
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    LOS_TraceStop();

    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 窗一断言: tick 的 IN/OUT 帧数==0(默认名单降噪——按真实 vector 槽号 15 断言);
     * 测试中断恰 1 对 IN/OUT(信)+1 TRIGGER */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, TRACE_SCN_TICK_VEC), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, TRACE_SCN_TICK_VEC), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, vecId), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, vecId), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST), 1, 1, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType & 0xF0) == TRACE_HWI_FLAG) {
            hwiFrameCnt++;
        }
    }
    /* 全窗 HWI 帧仅来自测试中断(CREATE/ENABLE/TRIGGER/IN/OUT/DELETE 族), 无 tick 噪声混入 */
    ICUNIT_GOTO_EQUAL(hwiFrameCnt >= 5, TRUE, hwiFrameCnt, EXIT); /* 5: CREATE+SHARE+ENABLE+TRIG+IN/OUT 至少 */

    /* 窗二: mask=0x40(仅 TASK)——HWI/SWTMR 静默但 trace 仍活 */
    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SWTMR_CREATE(3, LOS_SWTMR_MODE_PERIOD, Scn042SwtmrHandler, &swtmrId, 0); /* 3: interval */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn042HwiHandler, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestHwiTrigger(HWI_NUM_TEST);
    LOS_TaskDelay(5); /* 5: 覆盖定时器到期+tick 流 */
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    (VOID)LOS_SwtmrStop(swtmrId);
    (VOID)LOS_SwtmrDelete(swtmrId);
    LOS_TraceStop();

    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 窗二断言: HWI 类与 SWTMR 类帧数全 0(静默源于掩码) */
    for (i = 0; i < frameCnt; i++) {
        if (((frames[i].eventType & 0xF0) == TRACE_HWI_FLAG) ||
            ((frames[i].eventType & 0xF0) == TRACE_SWTMR_FLAG)) {
            ICUNIT_GOTO_EQUAL(frames[i].eventType, 0, frames[i].eventType, EXIT);
        }
        if ((frames[i].eventType == TASK_DELAY) || (frames[i].eventType == TASK_SWITCH)) {
            taskFrameCnt++;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(taskFrameCnt, 0, taskFrameCnt, EXIT); /* TASK 类帧>0: trace 仍活非停摆 */

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    (VOID)LOS_SwtmrDelete(swtmrId);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace042(VOID)
{
    TEST_ADD_CASE("ItLosTrace042", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
