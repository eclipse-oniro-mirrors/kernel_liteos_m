/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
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
#include "It_los_pm.h"

static volatile UINT32 g_pmReadLockIsrRet008 = 0xFF;
static volatile UINT32 g_pmReadLockIsrDone008 = 0;

static VOID HwiF008(VOID)
{
    TestHwiClear(HWI_NUM_TEST);

    g_pmReadLockIsrRet008 = LOS_PmReadLock();
    g_pmReadLockIsrDone008 = 1;
}

static UINT32 DeviceSuspend008(UINT32 mode)
{
    (VOID)mode;
    return LOS_OK;
}

static VOID DeviceResume008(UINT32 mode)
{
    (VOID)mode;
    return;
}

static LosPmDevice g_pmDevice008 = {
    .suspend = DeviceSuspend008,
    .resume = DeviceResume008,
};

/* Summary: PmModeSet/PmRegister/PmModeGet; expects OK/PM_HANDLER_NULL, curMode=LOS_SYS_NORMAL_SLEEP. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;
    LOS_SysSleepEnum curMode;
    HWI_PRIOR_T hwiPrio = 3;
    HWI_MODE_T mode = 0;

    ret = LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_PmRegister(LOS_PM_TYPE_DEVICE, &g_pmDevice008);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_PmModeSet(LOS_SYS_DEEPSLEEP_RETENTION);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PM_HANDLER_NULL, ret, EXIT);
    curMode = LOS_PmModeGet();
    ICUNIT_GOTO_EQUAL(curMode, LOS_SYS_NORMAL_SLEEP, curMode, EXIT);

    ret = LOS_PmModeSet(LOS_SYS_RUNSTOP);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PM_HANDLER_NULL, ret, EXIT);
    curMode = LOS_PmModeGet();
    ICUNIT_GOTO_EQUAL(curMode, LOS_SYS_NORMAL_SLEEP, curMode, EXIT);

    g_pmReadLockIsrRet008 = 0xFF;
    g_pmReadLockIsrDone008 = 0;
    ret = LOS_HwiCreate(HWI_NUM_TEST, hwiPrio, mode, (HWI_PROC_FUNC)HwiF008, NULL);
#ifdef LOSCFG_KERNEL_SMP
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
#endif
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    TestHwiTrigger(HWI_NUM_TEST);
    loop = 0;
    while ((g_pmReadLockIsrDone008 == 0) && (loop < 100)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_pmReadLockIsrDone008, 1, g_pmReadLockIsrDone008, EXIT);
    ICUNIT_GOTO_EQUAL(g_pmReadLockIsrRet008, LOS_OK, g_pmReadLockIsrRet008, EXIT);

    ret = TestHwiDelete(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_PmUnregister(LOS_PM_TYPE_DEVICE, &g_pmDevice008);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    return LOS_OK;

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    (VOID)LOS_PmUnregister(LOS_PM_TYPE_DEVICE, &g_pmDevice008);
    (VOID)LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNELEXT_POWER
 * @par TestCase_Number
 * ItLosPm008
 * @par TestCase_TestCase_Type
 * Function test
 * @brief LOS_PmModeSet handler-missing guards for retention/runstop and LOS_PmReadLock called from an interrupt.
 * @par TestCase_Pretreatment_Condition
 * task context, PM module enabled, default sysctrl (no retention/runstop hooks registered).
 * @par TestCase_Test_Steps
 * step1: register a minimal device and call LOS_PmModeSet with DEEPSLEEP_RETENTION and RUNSTOP.
 * step2: call LOS_PmReadLock from a hardware interrupt.
 * @par TestCase_Expected_Result
 * 1.Both mode requests are rejected with LOS_ERRNO_PM_HANDLER_NULL and the mode stays LOS_SYS_NORMAL_SLEEP.
 * 2.LOS_PmReadLock returns LOS_OK even though its event read is rejected in interrupt context.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * LIGHT/DEEP handler-missing guards are unreachable here: the default sysctrl provides ArchEnterSleep for them.
 */

VOID ItLosPm008(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosPm008", Testcase, TEST_LOS, TEST_FN_KERNELEXT_POWER, TEST_LEVEL1, TEST_FUNCTION);
}
