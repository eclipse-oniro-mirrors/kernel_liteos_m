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
 * @tc.name      ItLosTrace069
 * @tc.desc      跨核高优抢占因果：唤醒帧先于目标核切换帧、old/new 字段 SMP 保持修复语义。
 * @tc.coverage branch: OsSchedResched TASK_SWITCH 埋点(old/new 真实值) + SMP 目标核 IPI 调度
 */

/* 用例简要描述: 跨核高优抢占因果：唤醒帧先于目标核切换帧、old/new 字段 SMP 保持修复语义
 * 1) 归一化会话: MaskSet(TASK)→Stop→Reset→Start;
 * 2) 双核: 建自旋者(绑核 1, 优先级 25)有界自旋等高优标志; 让 2 tick 确认自旋中;
 *    本任务创建高优任务(绑核 1, 优先级 23)——内核向核 1 发调度 IPI, 高优在核 1 抢占自旋者;
 *    高优任务入口: 置高优标志→发 EASY 抢占后标记(0xB101)→停车;
 * 3) 有界等自旋者退出→Stop 封窗→遍历:
 *    TASK_CREATE(高优)帧 eventCount 先于 TASK_SWITCH(高优)帧(唤醒侧先于目标核切换);
 *    SWITCH 帧 identity==高优 tid、oldPrio==自旋者 25≠newPrio==23、curTask==自旋者、
 *    cpuId==目标核(双核=1, 单核退化=0 且 curTask∈{本任务,自旋者}——单核同优先级轮转);
 *    EASY 抢占后标记帧 curTask==高优且 eventCount 后于 SWITCH 帧(切换后方可执行);
 * 4) 通用清理。 */

static volatile UINT32 g_scn069HighRan;
static volatile UINT32 g_scn069SpinnerDone;

static UINT32 Scn069Spinner(UINT32 arg)
{
    UINT64 startTick;
    (VOID)arg;
    /* 有界自旋等高优标志(tick 上界自保护, C2; 140 惯例) */
    startTick = LOS_TickCountGet();
    while ((g_scn069HighRan == 0) && ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }
    g_scn069SpinnerDone = 1;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Scn069High(UINT32 arg)
{
    (VOID)arg;
    g_scn069HighRan = 1;
    LOS_TRACE_EASY(0x7, 0xB101); /* 抢占后标记(切入后执行) */
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 testTid;
    UINT32 spinTid = (UINT32)-1;
    UINT32 highTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxCreate;
    INT32 idxSw;
    INT32 idxMk;

    testTid = LOS_CurTaskIDGet();
    g_scn069HighRan = 0;
    g_scn069SpinnerDone = 0;

    /* 步骤1: 归一化会话(TASK) */
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 自旋者(双核绑核 1) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn069Spinner;
    taskParam.usTaskPrio = TASK_PRIO_TEST; /* 25 */
    taskParam.pcName = "scn069S";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
#endif
    ret = LOS_TaskCreate(&spinTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 让 2 tick 确认自旋者已起跑(时序容差, C3) */
    LOS_TaskDelay(2);

    /* 高优任务(23)——双核绑核 1 触发目标核 IPI 抢占; 单核创建即抢占本任务 */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn069High;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 2; /* 23 */
    taskParam.pcName = "scn069H";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
#endif
    ret = LOS_TaskCreate(&highTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 有界等自旋者退出自旋(高优已运行并置标志) */
    startTick = LOS_TickCountGet();
    while ((g_scn069SpinnerDone < 1) && ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

    /* 步骤3: Stop 封窗→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxCreate = TraceScnIndex(frames, frameCnt, TASK_CREATE, highTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxCreate, -1, idxCreate, EXIT);
    idxSw = TraceScnIndex(frames, frameCnt, TASK_SWITCH, highTid, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxSw, -1, idxSw, EXIT);
    idxMk = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0xB101, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxMk, -1, idxMk, EXIT);

    /* 3-1 唤醒侧先于目标核切换: CREATE(高优) < SWITCH(高优) < EASY 抢占后标记 */
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxCreate], &frames[idxSw]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxSw], &frames[idxMk]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxCreate].curTask), testTid, TRACE_SCN_TID_OF(frames[idxCreate].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxMk].curTask), highTid, TRACE_SCN_TID_OF(frames[idxMk].curTask), EXIT);

    /* 3-2 old/new 字段 SMP 保持 PR1290 修复语义(非恒等): oldPrio≠newPrio */
    ICUNIT_GOTO_EQUAL(frames[idxSw].params[0], TASK_PRIO_TEST, frames[idxSw].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxSw].params[2], TASK_PRIO_TEST - 2, frames[idxSw].params[2], EXIT);
    ICUNIT_GOTO_NOT_EQUAL(frames[idxSw].params[0], frames[idxSw].params[2], frames[idxSw].params[0], EXIT);

    /* 3-3 切换发生在目标核且切出者可归因: 双核=自旋者在核 1 被切出; 单核=本任务被抢占 */
#if TRACE_SCN_SMP_DUALCORE
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxSw], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxSw].curTask), spinTid, TRACE_SCN_TID_OF(frames[idxSw].curTask), EXIT);
#else
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxSw], 0), TRUE, 0, EXIT);
    /* 单核: 高优创建时当前运行者为本任务或同优先级轮转的自旋者(均为 25), 二者皆合法被切出者 */
    ICUNIT_GOTO_EQUAL(((TRACE_SCN_TID_OF(frames[idxSw].curTask) == testTid) || (TRACE_SCN_TID_OF(frames[idxSw].curTask) == spinTid)), TRUE, 0, EXIT);
#endif

EXIT:
    (VOID)LOS_TaskDelete(spinTid);
    (VOID)LOS_TaskDelete(highTid);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace069(VOID)
{
    TEST_ADD_CASE("ItLosTrace069", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
