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

#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

/*
 * @tc.name      ItLosTrace065
 * @tc.desc      跨核中断响应帧的核归属与 IN/OUT 同核配对。
 * @tc.coverage branch: OsIntHandle HWI_RESPONSE_IN/OUT 单发 + CORE_MSG cpuId 入队时刻取值
 */

static VOID Scn065HwiHandler(VOID *parm)
{
    (VOID)parm;
    TestHwiClear(HWI_NUM_TEST); /* the board TIMER1 level-irq: clear raw intr to avoid PLIC claim re-entry storm */
}


static UINT32 Scn065HwiTaskA(UINT32 arg)
{
    UINT32 ret;
    UINT32 k;
    (VOID)arg;
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn065HwiHandler, NULL); /* 2: 中断优先级 */
    if (ret != LOS_OK) {
        g_traceFlag[0]++;
        LOS_TaskDelay(100);
        return 0;
    }
    (VOID)LOS_HwiEnable(HWI_NUM_TEST);
    for (k = 0; k < 2; k++) { /* 2: 触发次数 */
        TestHwiTrigger(HWI_NUM_TEST);
        LOS_TaskDelay(1); /* 1: 间隔保逐次入 ISR(173 惯例) */
    }
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    g_traceFlag[0]++;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

#if TRACE_SCN_SMP_DUALCORE
static UINT32 Scn065HwiTaskB(UINT32 arg)
{
    UINT32 ret;
    UINT32 k;
    (VOID)arg;
    ret = LOS_HwiCreate(HWI_NUM_TEST0, 2, 0, (HWI_PROC_FUNC)Scn065HwiHandler, NULL); /* 2: 中断优先级 */
    if (ret != LOS_OK) {
        g_traceFlag[0]++;
        LOS_TaskDelay(100);
        return 0;
    }
    (VOID)LOS_HwiEnable(HWI_NUM_TEST0);
    for (k = 0; k < 2; k++) { /* 2: 触发次数 */
        TestHwiTrigger(HWI_NUM_TEST0);
        LOS_TaskDelay(1); /* 1: 间隔保逐次入 ISR */
    }
    (VOID)TestHwiDelete(HWI_NUM_TEST0);
    g_traceFlag[0]++;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}
#endif

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 aTid = (UINT32)-1;
    UINT32 bTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 vecA = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE;
#if TRACE_SCN_SMP_DUALCORE
    UINT32 vecB = (UINT32)HWI_NUM_TEST0 + TRACE_SCN_HWI_VEC_BASE;
#endif
    UINT32 i;
    UINT32 inA = 0;
    UINT32 outA = 0;
#if TRACE_SCN_SMP_DUALCORE
    UINT32 inB = 0;
    UINT32 outB = 0;
#endif

    g_traceFlag[0] = 0;

    /* 步骤1: 归一化(HWI) */
    ret = TraceScnSessionBegin(TRACE_HWI_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 核 0 任务注册+软触发中断 A */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn065HwiTaskA;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn065A";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&aTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] < 1) && ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

#if TRACE_SCN_SMP_DUALCORE
    /* 核 1 任务注册+软触发中断 B */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn065HwiTaskB;
    taskParam.pcName = "scn065B";
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] < 2) && ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }
#endif

    /* 步骤3: Stop 封窗→遍历 */
    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == 0) {
            continue;
        }
        if (frames[i].identity == vecA) {
            if (frames[i].eventType == HWI_RESPONSE_IN) {
                inA++;
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[i], 0), TRUE, 0, EXIT);
                ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[i], 1), TRUE, 0, EXIT);
                ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), aTid, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
            } else if (frames[i].eventType == HWI_RESPONSE_OUT) {
                outA++;
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[i], 0), TRUE, 0, EXIT);
            }
        }
#if TRACE_SCN_SMP_DUALCORE
        else if (frames[i].identity == vecB) {
            if (frames[i].eventType == HWI_RESPONSE_IN) {
                inB++;
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[i], 1), TRUE, 0, EXIT);
                ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[i], 1), TRUE, 0, EXIT);
                ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), bTid, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
            } else if (frames[i].eventType == HWI_RESPONSE_OUT) {
                outB++;
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[i], 1), TRUE, 0, EXIT);
            }
        }
#endif
    }
    ICUNIT_GOTO_EQUAL(inA, 2, inA, EXIT);
    ICUNIT_GOTO_EQUAL(outA, 2, outA, EXIT);
#if TRACE_SCN_SMP_DUALCORE
    ICUNIT_GOTO_EQUAL(inB, 2, inB, EXIT);
    ICUNIT_GOTO_EQUAL(outB, 2, outB, EXIT);
#endif

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace065(VOID)
{
    TEST_ADD_CASE("ItLosTrace065", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
