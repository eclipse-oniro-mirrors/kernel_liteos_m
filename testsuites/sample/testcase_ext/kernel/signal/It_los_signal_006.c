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

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */


static UINT32 g_sigRetInHwi006 = 0;
static volatile UINT32 g_hwiDone006 = 0;
static volatile UINT32 g_subDone006 = 0;
static UINT32 g_subRet006 = 0;

static VOID HwiHandler006(VOID)
{
    sigset_t set;
    siginfo_t info;

    (VOID)sigemptyset(&set);
    (VOID)sigaddset(&set, SIGUSR1);

    g_sigRetInHwi006 = LOS_SignalWait(&set, &info, 10);
    g_hwiDone006 = 1;
}

static VOID SubTask006(VOID)
{
    UINT32 ret;
    sigset_t set;
    sigset_t oldSet;
    siginfo_t info;
    UINT32 loop;

    (VOID)sigemptyset(&oldSet);
    (VOID)sigemptyset(&set);
    (VOID)sigaddset(&set, SIGUSR2);
    ret = LOS_SignalMask(SIG_BLOCK, NULL, &oldSet);
    if (ret != LOS_ERRNO_SIGNAL_INVALID) {
        goto OUT;
    }

    ret = LOS_SignalMask(SIG_UNBLOCK, &set, NULL);
    if (ret != LOS_OK) {
        goto OUT;
    }

    ret = LOS_SignalMask(SIG_BLOCK, &set, NULL);
    if (ret != LOS_OK) {
        goto OUT;
    }
    ret = LOS_SignalMask(SIG_SETMASK, &set, &oldSet);
    if (ret != LOS_OK) {
        goto OUT;
    }
    (VOID)sigemptyset(&set);
    ret = LOS_SignalMask(SIG_SETMASK, &set, NULL);
    if (ret != LOS_OK) {
        goto OUT;
    }

    ret = LOS_SignalMask(0x99, &set, NULL);
    if (ret != LOS_OK) {
        goto OUT;
    }

    (VOID)sigemptyset(&set);
    (VOID)sigaddset(&set, SIGUSR1);
    ret = LOS_SignalWait(&set, &info, 0);
    if (ret != LOS_ERRNO_SIGNAL_INVALID) {
        goto OUT;
    }

    g_hwiDone006 = 0;
    g_sigRetInHwi006 = 0;
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)HwiHandler006, NULL);
#ifdef LOSCFG_KERNEL_SMP
        (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
#endif
    if (ret != LOS_OK) {
        goto OUT;
    }
    LOS_HwiEnable(HWI_NUM_TEST);
    LOS_HwiTrigger(HWI_NUM_TEST);

    loop = 0;
    while ((g_hwiDone006 == 0) && (loop < 1000)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    if (g_hwiDone006 != 1) {
        ret = LOS_NOK;
        goto OUT;
    }
    if (g_sigRetInHwi006 != LOS_ERRNO_SIGNAL_PEND_INTERR) {
        ret = LOS_NOK;
        goto OUT;
    }
    ret = LOS_OK;

OUT:
    g_subRet006 = ret;
    g_subDone006 = 1;
}

/* Summary: SignalWait (from a helper task); expects OK, g_subDone006=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 auxTid;
    UINT32 loop;
    TSK_INIT_PARAM_S taskParam;

    g_subDone006 = 0;
    g_subRet006 = 0xFF;

    (VOID)memset_s(&taskParam, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)SubTask006;
    taskParam.usTaskPrio = 10;
    taskParam.pcName = "TaskTC006";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_ATTR_JOINABLE;
#ifdef LOSCFG_KERNEL_SMP
    taskParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
    ret = LOS_TaskCreate(&auxTid, &taskParam);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    loop = 0;
    while ((g_subDone006 == 0) && (loop < 3000)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_ASSERT_EQUAL(g_subDone006, 1, g_subDone006);

    ret = LOS_TaskJoin(auxTid, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ICUNIT_ASSERT_EQUAL(g_subRet006, LOS_OK, g_subRet006);
    ICUNIT_ASSERT_EQUAL(g_sigRetInHwi006, LOS_ERRNO_SIGNAL_PEND_INTERR, g_sigRetInHwi006);

    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_SIGNAL
 * @par TestCase_Number
 * ItLosSignal006
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_SignalMask/LOS_SignalWait defensive branches
 * @par TestCase_Pretreatment_Condition
 * ARM board (signal context support).
 * @par TestCase_Test_Steps
 * step1: in a joinable subtask, run SignalMask NULL-set/UNBLOCK/illegal-how/SETMASK-restore.
 * step2: SignalWait with no pending signal and timeout 0.
 * step3: create+enable+trigger HWI, call SignalWait inside handler, bounded wait, delete HWI.
 * @par TestCase_Expected_Result
 * 1.NULL set rejected with LOS_ERRNO_SIGNAL_INVALID.
 * 2.timeout 0 rejected with LOS_ERRNO_SIGNAL_INVALID.
 * 3.Interrupt context rejected with LOS_ERRNO_SIGNAL_PEND_INTERR.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosSignal006(VOID)
{
    TEST_ADD_CASE("ItLosSignal006", Testcase, TEST_LOS, TEST_FN_KERNEL_SIGNAL, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
