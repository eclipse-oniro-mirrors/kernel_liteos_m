/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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

#include "It_los_signal.h"
#include "los_task.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

static volatile UINT32 g_regFlag007 = 0;
static volatile UINT32 g_subDone007 = 0;
static UINT32 g_handlerCnt007 = 0;
static UINT32 g_send1Ret007 = 0xFF;
static UINT32 g_send2Ret007 = 0xFF;

#define SIGNAL007_DELAY_TICKS 30

static VOID SigHandler007(INT32 sigNo)
{
    if (sigNo == SIGUSR1) {
        g_handlerCnt007++;
    }
}

static VOID SubTask007(VOID)
{
    (VOID)LOS_SignalSet(SIGUSR1, SigHandler007);
    g_regFlag007 = 1;

    (VOID)LOS_TaskDelay(SIGNAL007_DELAY_TICKS);

    g_subDone007 = 1;
}

/* Summary: SignalSend(auxTid); expects OK, g_regFlag007=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 auxTid;
    UINT32 loop;
    TSK_INIT_PARAM_S taskParam;

    g_regFlag007 = 0;
    g_subDone007 = 0;
    g_handlerCnt007 = 0;
    g_send1Ret007 = 0xFF;
    g_send2Ret007 = 0xFF;

    (VOID)memset_s(&taskParam, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)SubTask007;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "TaskSig007";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;

#ifdef LOSCFG_KERNEL_SMP
    taskParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
    taskParam.uwResved = LOS_TASK_ATTR_JOINABLE;
    ret = LOS_TaskCreate(&auxTid, &taskParam);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    loop = 0;
    while ((g_regFlag007 == 0) && (loop < 3000)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_regFlag007, 1, g_regFlag007, EXIT);

    g_send1Ret007 = LOS_SignalSend(auxTid, SIGUSR1);
    ICUNIT_GOTO_EQUAL(g_send1Ret007, LOS_OK, g_send1Ret007, EXIT);
    g_send2Ret007 = LOS_SignalSend(auxTid, SIGUSR1);
    ICUNIT_GOTO_EQUAL(g_send2Ret007, LOS_OK, g_send2Ret007, EXIT);

    loop = 0;
    while ((g_subDone007 == 0) && (loop < 3000)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_subDone007, 1, g_subDone007, EXIT);

    ret = LOS_TaskJoin(auxTid, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ICUNIT_GOTO_EQUAL(g_handlerCnt007, 1, g_handlerCnt007, EXIT);

    return LOS_OK;

EXIT:
    (VOID)LOS_TaskJoin(auxTid, NULL);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_SIGNAL
 * @par TestCase_Number
 * ItLosSignal007
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test duplicate same-number signal delivery reuses the siginfo node
 * @par TestCase_Pretreatment_Condition
 * ARM board (signal context support).
 * @par TestCase_Test_Steps
 * step1: joinable subtask (higher prio) registers SIGUSR1 handler then delays 30 ticks.
 * step2: main task sends the same signal twice back-to-back (first arms SignalEntry,
 *        second reuses the existing siginfo list node, los_signal.c:99-101).
 * step3: bounded-poll subtask completion, join, assert both sends return LOS_OK and
 *        the handler executed exactly once.
 * @par TestCase_Expected_Result
 * 1.both LOS_SignalSend calls return LOS_OK.
 * 2.handler executes exactly once (one pending bit + one reused list node).
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosSignal007(VOID)
{
    TEST_ADD_CASE("ItLosSignal007", Testcase, TEST_LOS, TEST_FN_KERNEL_SIGNAL, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
