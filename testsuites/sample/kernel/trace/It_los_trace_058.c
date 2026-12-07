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
 * @tc.name      ItLosTrace058
 * @tc.desc      多上下文 curTask 归属：任务/中断/定时器回调三上下文。
 * @tc.coverage scenario: curTask=发射时刻上下文(入队时刻语义, 非打包时刻)——三上下文各归其主
 */

/* 用例简要描述: 多上下文 curTask 归属：同一用户事件型分别在任务/软触发中断 ISR/软定时器回调三上下文发出，dump 帧 curTask 逐帧归属各自发射者而非 TracePacker（打包时刻假设被证伪——入队时刻语义），ISR 帧 hwiActive==1、任务/回调帧 hwiActive==0，三帧 curTask 互不相同
 * 1) 归一(默认 mask——用户事件经 M1 重叠仍放行)+清窗;
 * 2) 新建任务 T-A(发 EASY(0x5) 后置标志自退出);
 * 3) 创建+触发测试中断, ISR 内采样 g_isrTid 并发 EASY(0x6);
 * 4) 创建单次定时器(回调内采样 g_tmrTid 并发 EASY(0x7)), Start 后睡过到期;
 * 5) Stop→遍历: 三帧在窗, curTask 分别==T-A tid/被中断任务 tid(==g_isrTid)/回调采样 tid;
 *    ISR 帧 hwiActive==1, 任务/回调帧==0; 三帧 curTask 互不相同;
 * 6) 清理(任务/中断/定时器无条件删)。 */

static volatile UINT32 g_scn058TaDone;
static volatile UINT32 g_scn058IsrDone;
static volatile UINT32 g_scn058TmrDone;
static volatile UINT32 g_scn058IsrTid;
static volatile UINT32 g_scn058TmrTid;

static UINT32 Scn058TaskA(UINT32 arg)
{
    (VOID)arg;
    LOS_TRACE_EASY(0x5, 0x55); /* 0x5: T-A 帧型号 */
    g_scn058TaDone = 1;
    return 0;
}

static VOID Scn058HwiHandler(VOID *parm)
{
    (VOID)parm;
    g_scn058IsrTid = LOS_CurTaskIDGet(); /* ISR 内=被打断任务 id */
    LOS_TRACE_EASY(0x6, 0x66); /* 0x6: ISR 帧型号 */
    g_scn058IsrDone = 1;
}

static VOID Scn058SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
    g_scn058TmrTid = LOS_CurTaskIDGet(); /* 回调内=Swt_Task id 对拍 */
    LOS_TRACE_EASY(0x7, 0x77); /* 0x7: 回调帧型号 */
    g_scn058TmrDone = 1;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 taTid = (UINT32)-1;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 i;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxTa, idxIsr, idxTmr;

    testTid = LOS_CurTaskIDGet();
    g_scn058TaDone = 0;
    g_scn058IsrDone = 0;
    g_scn058TmrDone = 0;

    /* 步骤1: 归一(单 SEM flag 掩码)+清窗——用户事件经 M1(0xFFFFFFF0 与任意非零 mask 位
     * 重叠)恒放行, 而全量场景下默认 0x60 掩码会让 shell 任务周期唤醒/tick/packer 的
     * TASK/HWI 噪声帧灌入窗口, 曾把最老的用户帧(T-A)环绕挤出(20261127_150047 全量轮
     * 实证)——本用例只断言 3 条 EASY 帧与全局采样, 单 flag 掩码令窗口只含用户帧, 环绕
     * 不可能发生; "默认 0x60 下用户事件仍记录"的契约由 ItLosTrace059 阶段一承载, 此处不重复 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 任务上下文 T-A(高优先级, 发帧后自退出) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn058TaskA;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 5; /* 5: T-A 抢占执行后退出 */
    taskParam.pcName = "scn058A";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    ret = LOS_TaskCreate(&taTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (i = 0; (g_scn058TaDone == 0) && (i < 100000); i++) { /* 有界等 T-A 完成 */
    }

    /* 步骤3: 中断上下文(软触发) */
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn058HwiHandler, NULL); /* 2: 优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_HwiTrigger(HWI_NUM_TEST);
    for (i = 0; (g_scn058IsrDone == 0) && (i < 100000); i++) { /* 有界等 ISR 完成 */
    }
    ICUNIT_GOTO_EQUAL(g_scn058IsrDone, 1, g_scn058IsrDone, EXIT);

    /* 步骤4: 定时器回调上下文(非 IN_ISR 模式=回调跑在 Swt_Task) */
    ret = LOS_SWTMR_CREATE(2, LOS_SWTMR_MODE_ONCE, Scn058SwtmrHandler, &swtmrId, 0); /* 2: interval */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TaskDelay(4); /* 4: 睡过到期+回调完成 */
    ICUNIT_GOTO_EQUAL(g_scn058TmrDone, 1, g_scn058TmrDone, EXIT);
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    /* 步骤5: Stop 后遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxTa = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x5, 0x55, 0);
    idxIsr = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x6, 0x66, 0);
    idxTmr = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0x77, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxTa, -1, idxTa, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxIsr, -1, idxIsr, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxTmr, -1, idxTmr, EXIT);

    /* 5-1 任务上下文: curTask==T-A tid(入队时刻语义) */
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxTa].curTask), taTid, TRACE_SCN_TID_OF(frames[idxTa].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTa], 0), TRUE, 0, EXIT);
    /* 5-2 ISR 上下文: curTask==被中断任务(==g_isrTid==本任务)且 hwiActive==1 */
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxIsr].curTask), g_scn058IsrTid, TRACE_SCN_TID_OF(frames[idxIsr].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(g_scn058IsrTid, testTid, g_scn058IsrTid, EXIT); /* ISR 打断的是本任务 */
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxIsr], 1), TRUE, 0, EXIT);
    /* 5-3 回调上下文: curTask==回调采样 tid(发射时刻自洽); hwiActive 按板配置自适应——
     * qemu 板 target_config.h 硬定义 LOSCFG_BASE_CORE_SWTMR_IN_ISR=1(Kconfig 未设,
     * 批次问题记录 20261126_0003), 回调在 tick ISR 内联执行(hwiActive==1,
     * curTask==被打断任务); 任务模式板回调跑在 Swt_Task(hwiActive==0) */
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxTmr].curTask), g_scn058TmrTid, TRACE_SCN_TID_OF(frames[idxTmr].curTask), EXIT);
#if defined(LOSCFG_BASE_CORE_SWTMR_IN_ISR)
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTmr], 1), TRUE, 0, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTmr], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(g_scn058TmrTid, testTid, g_scn058TmrTid, EXIT); /* Swt_Task 上下文独立 */
#endif
    /* 5-4 三帧 curTask 互不相同且均非打包任务(打包时刻假设被证伪) */
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxTa].curTask), TRACE_SCN_TID_OF(frames[idxIsr].curTask), TRACE_SCN_TID_OF(frames[idxTa].curTask), EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxTa].curTask), TRACE_SCN_TID_OF(frames[idxTmr].curTask), TRACE_SCN_TID_OF(frames[idxTa].curTask), EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TRACE_SCN_TID_OF(frames[idxIsr].curTask), TRACE_SCN_TID_OF(frames[idxTmr].curTask), TRACE_SCN_TID_OF(frames[idxIsr].curTask), EXIT);

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    (VOID)LOS_SwtmrDelete(swtmrId);
    (VOID)LOS_TaskDelete(taTid);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace058(VOID)
{
    TEST_ADD_CASE("ItLosTrace058", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
