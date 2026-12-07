/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided the following conditions:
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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS
 * OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL
 * THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT
 * OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

/*
 * @tc.name      ItLosTrace075
 * @tc.desc      任一核 shell 控制等效：控制面作用于全局流（跨核生效）。
 * @tc.coverage branch: LOS_TraceStart/Stop 状态全局作用域(OsTraceHook 单点判 g_enableTrace, T9)
 */

/* 用例简要描述: 任一核 shell 控制等效：控制面作用于全局流（跨核生效）
 * 1) 建控制任务(双核绑核 1, shell trace_start/stop/mask 的内核 API 等效直调载体):
 *    pend(go)→唤醒后自核 1 执行归一化会话 Stop→Reset→MaskSet(SEM)→Start(返回值存全局)→
 *    置已启动标志→发 EASY 控制核标记(0xC001)→停车;
 * 2) 本任务有界等已启动标志→断言对端核 Start 返回 LOS_OK;
 * 3) 建负载任务(双核绑核 0): pend(go2)→唤醒后发 5 条 EASY 负载标记(0xD000+i)→置完成;
 * 4) 本任务有界等负载完成→Stop 封窗→遍历: 负载标记帧恰 5 条且 curTask==负载任务——
 *    核 1 发起的 Start 对核 0 事件流全局生效(控制面任一核等效);
 *    控制核标记帧恰 1 条且 curTask==控制任务;
 * 5) Stop 后本任务发 EASY 停止后标记(0xDFFF)不应入窗(对端核 Stop 链路同构, 本核发射亦静默);
 * 6) 单核退化: 双任务不绑核同口径; 通用清理。 */

static UINT32 g_scn075GoSem;
static UINT32 g_scn075Go2Sem;
static volatile UINT32 g_scn075CtrlRet = (UINT32)-1;
static volatile UINT32 g_scn075CtrlStarted;
static volatile UINT32 g_scn075CtrlDone;
static volatile UINT32 g_scn075LoadDone;

static UINT32 Scn075Ctrl(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn075GoSem, 100); /* 100: 有界等待启动指令 */
    LOS_TraceStop();
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    g_scn075CtrlRet = LOS_TraceStart(); /* 对端核发起 Start(返回值由本任务断言) */
    g_scn075CtrlStarted = 1;
    LOS_TRACE_EASY(0x7, 0xC001); /* 控制核标记 */
    g_scn075CtrlDone = 1;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Scn075Load(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn075Go2Sem, 100); /* 100: 有界等待启动指令 */
    for (i = 0; i < 5; i++) { /* 5: 负载标记数 */
        LOS_TRACE_EASY(0x7, 0xD000 + i);
    }
    g_scn075LoadDone = 1;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 ctrlTid = (UINT32)-1;
    UINT32 loadTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 cntCtrl = 0;
    UINT32 cntLoad = 0;
    UINT32 k;

    g_scn075CtrlRet = (UINT32)-1;
    g_scn075CtrlStarted = 0;
    g_scn075CtrlDone = 0;
    g_scn075LoadDone = 0;

    /* 信号量 */
    ret = LOS_SemCreate(0, &g_scn075GoSem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_scn075Go2Sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤1: 控制任务(双核绑核 1) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn075Ctrl;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn075C";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
#endif
    ret = LOS_TaskCreate(&ctrlTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_SemPost(g_scn075GoSem);

    /* 步骤2: 有界等对端核会话就绪 */
    startTick = LOS_TickCountGet();
    while ((g_scn075CtrlStarted < 1) && ((LOS_TickCountGet() - startTick) < 20)) { /* 20: tick 上界 */
    }

    /* 步骤3: 负载任务(双核绑核 0) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn075Load;
    taskParam.pcName = "scn075L";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&loadTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_SemPost(g_scn075Go2Sem);

    startTick = LOS_TickCountGet();
    while ((g_scn075LoadDone < 1) && ((LOS_TickCountGet() - startTick) < 20)) { /* 20: tick 上界 */
    }

    /* 步骤4: Stop 封窗(本核 Stop 与对端核 Start 链路同构)→遍历 */
    LOS_TraceStop();
    LOS_TRACE_EASY(0x7, 0xDFFF); /* 停止后标记(应静默不入窗) */
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (k = 0; k < frameCnt; k++) {
        if (frames[k].eventType != (TRACE_USER_DEFAULT_FLAG | 0x7)) {
            continue; /* 信号量 SEM 族帧不参与控制面审计 */
        }
        if (TRACE_SCN_TID_OF(frames[k].identity) == 0xC001) {
            cntCtrl++;
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[k].curTask), ctrlTid, TRACE_SCN_TID_OF(frames[k].curTask), EXIT);
        } else if (TRACE_SCN_TID_OF(frames[k].identity) == 0xDFFF) {
            ICUNIT_GOTO_EQUAL(0, 1, 0, EXIT); /* 停止后标记不应入窗 */
        } else if (((UINT32)frames[k].identity >= 0xD000) && ((UINT32)frames[k].identity <= 0xD004)) {
            cntLoad++;
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[k].curTask), loadTid, TRACE_SCN_TID_OF(frames[k].curTask), EXIT);
#if TRACE_SCN_SMP_DUALCORE
            ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[k], 0), TRUE, 0, EXIT); /* 核 0 负载全局生效 */
#endif
        }
    }
    ICUNIT_GOTO_EQUAL(g_scn075CtrlRet, LOS_OK, g_scn075CtrlRet, EXIT); /* 对端核 Start 等效 */
    ICUNIT_GOTO_EQUAL(cntCtrl, 1, cntCtrl, EXIT);
    ICUNIT_GOTO_EQUAL(cntLoad, 5, cntLoad, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(ctrlTid);
    (VOID)LOS_TaskDelete(loadTid);
    (VOID)LOS_SemDelete(g_scn075GoSem);
    (VOID)LOS_SemDelete(g_scn075Go2Sem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace075(VOID)
{
    TEST_ADD_CASE("ItLosTrace075", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
