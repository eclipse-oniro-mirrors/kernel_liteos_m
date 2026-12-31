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
#include "los_hwi.h"
#include "los_task.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

static UINT32 g_hwiSendRet008 = 0xFF;
static UINT32 g_waitRet008 = 0xFF;
static UINT32 g_waitSigno008 = 0xFF;
static UINT32 g_handlerCnt008 = 0;
static UINT32 g_handlerSnap008 = 0;
static volatile UINT32 g_hwiDone008 = 0;
static volatile UINT32 g_subDone008 = 0;
static UINT32 g_subRet008 = 0xFF;

static VOID SigHandler008(INT32 sigNo)
{
    if (sigNo == SIGUSR1) {
        g_handlerCnt008++;
    }
}

static VOID HwiHandler008(VOID)
{
    g_hwiSendRet008 = LOS_SignalSend(LOS_CurTaskIDGet(), SIGUSR1);
    g_hwiDone008 = 1;
}

static VOID SubTask008(VOID)
{
    UINT32 ret;
    sigset_t set;
    siginfo_t info;
    UINT32 loop;

    (VOID)LOS_SignalSet(SIGUSR1, SigHandler008);

    g_hwiDone008 = 0;
    g_hwiSendRet008 = 0xFF;
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)HwiHandler008, NULL);
#ifdef LOSCFG_KERNEL_SMP
        (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
#endif
    if (ret != LOS_OK) {
        goto OUT;
    }
    LOS_HwiEnable(HWI_NUM_TEST);
    LOS_HwiTrigger(HWI_NUM_TEST);

#ifdef LOSCFG_TEST_HWI_TRIG_ASYNC
    /* rk3568 GIC: SPI delivery is asynchronous (~us) - busy-wait briefly so
     * the ISR runs while THIS task is current; if it fired during the later
     * TaskDelay poll the ISR's LOS_CurTaskIDGet() would target whatever task
     * got scheduled and the signal would pend on the wrong task. */
    for (volatile UINT32 spin = 0; spin < 300000; spin++) {
        if (g_hwiDone008 == 1) {
            break;
        }
    }
#endif

    loop = 0;
    while ((g_hwiDone008 == 0) && (loop < 1000)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    if (g_hwiDone008 != 1) {
        ret = LOS_NOK;
        goto OUT;
    }
    if (g_hwiSendRet008 != LOS_OK) {
        ret = g_hwiSendRet008;
        goto OUT;
    }

    (VOID)sigemptyset(&set);
    (VOID)sigaddset(&set, SIGUSR1);
    (VOID)memset_s(&info, sizeof(siginfo_t), 0, sizeof(siginfo_t));
    ret = LOS_SignalWait(&set, &info, 100);
    g_waitRet008 = ret;
    g_waitSigno008 = (UINT32)info.si_signo;
    g_handlerSnap008 = g_handlerCnt008;
    if (ret != SIGUSR1) {
        goto OUT;
    }
    if (info.si_signo != SIGUSR1) {
        ret = LOS_NOK;
        goto OUT;
    }
    if (g_handlerCnt008 != 0) {
        ret = LOS_NOK;
        goto OUT;
    }
    ret = LOS_OK;

OUT:
    (VOID)LOS_SignalSend(LOS_CurTaskIDGet(), SIGUSR1);
    g_subRet008 = ret;
    g_subDone008 = 1;
}

/* Summary: LOS_SignalSend from a helper task (fast path); expects OK and g_subDone008 = 1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 auxTid;
    UINT32 loop;
    TSK_INIT_PARAM_S taskParam;

    g_hwiSendRet008 = 0xFF;
    g_waitRet008 = 0xFF;
    g_waitSigno008 = 0xFF;
    g_handlerCnt008 = 0;
    g_handlerSnap008 = 0;
    g_hwiDone008 = 0;
    g_subDone008 = 0;
    g_subRet008 = 0xFF;

    (VOID)memset_s(&taskParam, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)SubTask008;
    taskParam.usTaskPrio = 10;
    taskParam.pcName = "TaskSig008";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_ATTR_JOINABLE;
#ifdef LOSCFG_KERNEL_SMP
    taskParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
    ret = LOS_TaskCreate(&auxTid, &taskParam);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    loop = 0;
    while ((g_subDone008 == 0) && (loop < 3000)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_ASSERT_EQUAL(g_subDone008, 1, g_subDone008);

    ret = LOS_TaskJoin(auxTid, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ICUNIT_ASSERT_EQUAL(g_subRet008, LOS_OK, g_subRet008);
    ICUNIT_ASSERT_EQUAL(g_hwiSendRet008, LOS_OK, g_hwiSendRet008);
    ICUNIT_ASSERT_EQUAL(g_waitRet008, SIGUSR1, g_waitRet008);
    ICUNIT_ASSERT_EQUAL(g_waitSigno008, SIGUSR1, g_waitSigno008);
    ICUNIT_ASSERT_EQUAL(g_handlerSnap008, 0, g_handlerSnap008);

    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_SIGNAL
 * @par TestCase_Number
 * ItLosSignal008
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test LOS_SignalWait fast path after a signal sent from interrupt context
 * @par TestCase_Pretreatment_Condition
 * ARM board (signal context support + software hwi trigger).
 * @par TestCase_Test_Steps
 * step1: joinable subtask registers SIGUSR1 handler.
 * step2: create+enable+trigger HWI; inside the handler send the signal to the current
 *        (interrupted) task: only the pending flag is set, no immediate dispatch.
 * step3: back in task context call LOS_SignalWait: pending flag non-zero hits the fast
 *        path (los_signal.c:395-397), returns SIGUSR1 without sleeping.
 * step4: delete HWI; clear the leftover OS_TASK_FLAG_SIGNAL via one task-context
 *        self-send (SignalHandle cleanStatus=TRUE) so the subtask can exit and be joined.
 * @par TestCase_Expected_Result
 * 1.send inside HWI returns LOS_OK.
 * 2.LOS_SignalWait returns SIGUSR1 immediately, info.si_signo == SIGUSR1.
 * 3.handler is NOT dispatched by the fast path (snapshot count == 0).
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosSignal008(VOID)
{
    TEST_ADD_CASE("ItLosSignal008", Testcase, TEST_LOS, TEST_FN_KERNEL_SIGNAL, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
