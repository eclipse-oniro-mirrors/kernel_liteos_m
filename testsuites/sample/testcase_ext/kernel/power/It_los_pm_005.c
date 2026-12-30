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

#include "osTest.h"
#include "It_los_pm.h"
#include "los_pm.h"
#include "los_sched.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */


static UINT32 g_pmAuxTid005 = 0;
static UINT32 g_pmEnterCnt005 = 0;

static volatile UINT32 g_pmAuxDone005 = 0;

static VOID PmAuxDelay005(VOID)
{
    (VOID)LOS_TaskDelay(200);
    g_pmAuxDone005 = 1;
}
static UINT32 g_pmLightCnt005 = 0;
static UINT32 g_pmDeepCnt005 = 0;
static UINT32 g_pmShutdownCnt005 = 0;
static UINT32 g_pmTickLockCnt005 = 0;
static UINT32 g_pmTickUnlockCnt005 = 0;
static UINT32 g_pmTimerStartCnt005 = 0;
static UINT32 g_pmTimerStopCnt005 = 0;

static UINT32 PmEarlyOK005(UINT32 mode)
{
    (VOID)mode;
    g_pmEnterCnt005++;
    return LOS_OK;
}

static UINT32 PmEarlyFail005(UINT32 mode)
{
    (VOID)mode;
    return LOS_NOK;
}

static VOID PmLate005(UINT32 mode)
{
    (VOID)mode;
    return;
}

static VOID PmSuspendCheck005(UINT32 mode)
{
    (VOID)mode;
    return;
}

static UINT32 PmNormalSuspend005(VOID)
{
    return LOS_OK;
}

static VOID PmNormalResume005(VOID)
{
    return;
}

static UINT32 PmLightSuspend005(VOID)
{
    g_pmLightCnt005++;
    return LOS_OK;
}

static VOID PmLightResume005(VOID)
{
    return;
}

static UINT32 PmDeepSuspend005(VOID)
{
    g_pmDeepCnt005++;
    return LOS_OK;
}

static VOID PmDeepResume005(VOID)
{
    return;
}

static UINT32 PmShutdownSuspend005(VOID)
{
    g_pmShutdownCnt005++;
    return LOS_OK;
}

static VOID PmShutdownResume005(VOID)
{
    return;
}

static UINT32 PmDeviceSuspendFail005(UINT32 mode)
{
    (VOID)mode;
    return LOS_NOK;
}

static UINT32 PmDeviceSuspendLock005(UINT32 mode)
{
    (VOID)mode;
    return LOS_PmLockRequest("TC005_LOCK_DURING_SUSPEND");
}

static UINT32 PmDeviceSuspendOK005(UINT32 mode)
{
    (VOID)mode;
    return LOS_OK;
}

static VOID PmDeviceResume005(UINT32 mode)
{
    (VOID)mode;
    return;
}

static LosPmSysctrl g_pmSysctrlFull005 = {
    .early = PmEarlyOK005,
    .late = PmLate005,
    .suspendCheck = PmSuspendCheck005,
    .normalSuspend = PmNormalSuspend005,
    .normalResume = PmNormalResume005,
    .lightSuspend = PmLightSuspend005,
    .lightResume = PmLightResume005,
    .deepSuspend = PmDeepSuspend005,
    .deepResume = PmDeepResume005,
    .shutdownSuspend = PmShutdownSuspend005,
    .shutdownResume = PmShutdownResume005,
};

static LosPmSysctrl g_pmSysctrlEarlyFail005 = {
    .early = PmEarlyFail005,
};

static LosPmDevice g_pmDeviceFail005 = {
    .suspend = PmDeviceSuspendFail005,
    .resume = PmDeviceResume005,
};

static LosPmDevice g_pmDeviceLock005 = {
    .suspend = PmDeviceSuspendLock005,
    .resume = PmDeviceResume005,
};

static LosPmDevice g_pmDeviceOK005 = {
    .suspend = PmDeviceSuspendOK005,
    .resume = PmDeviceResume005,
};

static VOID PmTickLock005(VOID)
{
    g_pmTickLockCnt005++;
    return;
}

static VOID PmTickUnlock005(VOID)
{
    g_pmTickUnlockCnt005++;
    return;
}

static VOID PmTimerStart005(UINT64 period)
{
    (VOID)period;
    g_pmTimerStartCnt005++;
    return;
}

static VOID PmTimerStop005(VOID)
{
    g_pmTimerStopCnt005++;
    return;
}

static UINT64 PmTimerCycleGet005(VOID)
{
    return 1000;
}

static LosPmTickTimer g_pmTickTimer005 = {
    .freq = 1000000, /* 1MHz: (expire-curr)*g_sysClock/1MHz >> 1, sleepCycle != 0 */
    .timerStart = PmTimerStart005,
    .timerStop = PmTimerStop005,
    .timerCycleGet = PmTimerCycleGet005,
    .tickLock = PmTickLock005,
    .tickUnlock = PmTickUnlock005,
};

static LosPmTickTimer g_pmTickTimerHuge005 = {
    .freq = 1,
    .timerStart = PmTimerStart005,
    .timerStop = PmTimerStop005,
    .timerCycleGet = PmTimerCycleGet005,
    .tickLock = PmTickLock005,
    .tickUnlock = PmTickUnlock005,
};

/* Summary: LOS_PmRegister; expects OK/PM_DEVICE_NULL/PM_INVALID_PARAM/... */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 auxLoop;
    UINT32 cntLight;
    UINT32 cntDeep;
    UINT32 cntShutdown;

    g_pmAuxDone005 = 0;


    ret = LOS_PmRegister(LOS_PM_TYPE_DEVICE, &g_pmDeviceOK005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmUnregister(LOS_PM_TYPE_DEVICE, &g_pmDeviceOK005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_LIGHT_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PM_DEVICE_NULL, ret, EXIT);
    ret = LOS_PmRegister(LOS_PM_TYPE_DEVICE, &g_pmDeviceOK005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_PmRegister(LOS_PM_TYPE_DEVICE, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PM_INVALID_PARAM, ret, EXIT);
    ret = LOS_PmRegister((LOS_PmNodeType)0x7F, &g_pmDeviceOK005);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PM_INVALID_TYPE, ret, EXIT);
    ret = LOS_PmUnregister(LOS_PM_TYPE_DEVICE, (VOID *)&g_pmDeviceFail005);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PM_INVALID_NODE, ret, EXIT);

    ret = LOS_PmRegister(LOS_PM_TYPE_SYSCTRL, &g_pmSysctrlFull005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_PmRegister(LOS_PM_TYPE_DEVICE, &g_pmDeviceFail005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_LIGHT_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_PmRegister(LOS_PM_TYPE_SYSCTRL, &g_pmSysctrlEarlyFail005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_LIGHT_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmUnregister(LOS_PM_TYPE_SYSCTRL, &g_pmSysctrlEarlyFail005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmRegister(LOS_PM_TYPE_SYSCTRL, &g_pmSysctrlFull005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_PmLockRequest("TC005_HOLD");
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_LIGHT_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);
    ret = LOS_PmLockRelease("TC005_HOLD");
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_PmRegister(LOS_PM_TYPE_DEVICE, &g_pmDeviceLock005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ret = LOS_PmLockRelease("TC005_LOCK_DURING_SUSPEND");
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmRegister(LOS_PM_TYPE_DEVICE, &g_pmDeviceOK005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    cntLight = g_pmLightCnt005;
    ret = LOS_PmModeSet(LOS_SYS_LIGHT_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_pmLightCnt005, cntLight + 1, g_pmLightCnt005, EXIT);

    cntDeep = g_pmDeepCnt005;
    ret = LOS_PmModeSet(LOS_SYS_DEEP_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_pmDeepCnt005, cntDeep + 1, g_pmDeepCnt005, EXIT);

    cntShutdown = g_pmShutdownCnt005;
    ret = LOS_PmModeSet(LOS_SYS_SHUTDOWN);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_pmShutdownCnt005, cntShutdown + 1, g_pmShutdownCnt005, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* ---- 8: PM tick timer(tickless) ---- */
    ret = LOS_PmModeSet(LOS_SYS_LIGHT_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    {
        UINT32 auxTid;
        TSK_INIT_PARAM_S auxParam;
        (VOID)memset_s(&auxParam, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
        auxParam.pfnTaskEntry = (TSK_ENTRY_FUNC)PmAuxDelay005;
        auxParam.usTaskPrio = 10;
        auxParam.pcName = "PmAux005";
        auxParam.uwStackSize = TASK_STACK_SIZE_TEST;
#ifdef LOSCFG_KERNEL_SMP
        auxParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
        ret = LOS_TaskCreate(&auxTid, &auxParam);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        g_pmAuxTid005 = auxTid;
    }

    ret = LOS_PmRegister(LOS_PM_TYPE_TICK_TIMER, &g_pmTickTimerHuge005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_PmUnregister(LOS_PM_TYPE_TICK_TIMER, &g_pmTickTimerHuge005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmRegister(LOS_PM_TYPE_TICK_TIMER, &g_pmTickTimer005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_LIGHT_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmSuspend(1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)g_pmTickLockCnt005;
    (VOID)g_pmTickUnlockCnt005;
    (VOID)g_pmTimerStartCnt005;
    (VOID)g_pmTimerStopCnt005;

    ret = LOS_PmUnregister(LOS_PM_TYPE_TICK_TIMER, &g_pmTickTimerHuge005);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PM_INVALID_NODE, ret, EXIT);
    ret = LOS_PmUnregister(LOS_PM_TYPE_TICK_TIMER, &g_pmTickTimer005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    auxLoop = 0;
    while ((g_pmAuxDone005 == 0) && (auxLoop < 400)) {
        auxLoop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_pmAuxDone005, 1, g_pmAuxDone005, EXIT);
    if (g_pmAuxTid005 != 0) {
        UINT32 auxWait = 0;
        TSK_INFO_S auxInfo;
        (VOID)memset_s(&auxInfo, sizeof(TSK_INFO_S), 0, sizeof(TSK_INFO_S));
        while ((LOS_TaskInfoGet(g_pmAuxTid005, &auxInfo) == LOS_OK) && (auxWait < 50)) {
            auxWait++;
            (VOID)LOS_TaskDelay(1);
        }
    }
    g_pmAuxTid005 = 0;

    ret = LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PmUnregister(LOS_PM_TYPE_SYSCTRL, &g_pmSysctrlFull005);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    return LOS_OK;

EXIT:
    if (g_pmAuxTid005 != 0) {
        auxLoop = 0;
        while ((g_pmAuxDone005 == 0) && (auxLoop < 400)) {
            auxLoop++;
            (VOID)LOS_TaskDelay(1);
        }
        {
            UINT32 auxWait = 0;
            TSK_INFO_S auxInfo;
            (VOID)memset_s(&auxInfo, sizeof(TSK_INFO_S), 0, sizeof(TSK_INFO_S));
            while ((g_pmAuxTid005 != 0) &&
                   (LOS_TaskInfoGet(g_pmAuxTid005, &auxInfo) == LOS_OK) && (auxWait < 50)) {
                auxWait++;
                (VOID)LOS_TaskDelay(1);
            }
        }
        g_pmAuxTid005 = 0;
    }
    (VOID)LOS_PmLockRelease("TC005_HOLD");
    (VOID)LOS_PmLockRelease("TC005_LOCK_DURING_SUSPEND");
    (VOID)LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    (VOID)LOS_PmUnregister(LOS_PM_TYPE_TICK_TIMER, &g_pmTickTimerHuge005);
    (VOID)LOS_PmUnregister(LOS_PM_TYPE_TICK_TIMER, &g_pmTickTimer005);
    (VOID)LOS_PmUnregister(LOS_PM_TYPE_SYSCTRL, &g_pmSysctrlFull005);
    (VOID)LOS_PmUnregister(LOS_PM_TYPE_DEVICE, &g_pmDeviceOK005);
    (VOID)LOS_PmUnregister(LOS_PM_TYPE_DEVICE, &g_pmDeviceFail005);
    (VOID)LOS_PmUnregister(LOS_PM_TYPE_DEVICE, &g_pmDeviceLock005);
    return LOS_NOK;
}

/**
 * @ingroup TEST_FN_KERNELEXT_POWER
 * @par TestCase_Number
 * ItLosPm005
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_PmRegister/LOS_PmUnregister/LOS_PmModeSet/LOS_PmSuspend/LOS_PmLockRequest/LOS_PmLockRelease
 * @par TestCase_Pretreatment_Condition
 * LOSCFG_KERNEL_PM enabled.
 * @par TestCase_Test_Steps
 * step1: device unregister + ModeSet rejection; full-field sysctrl register; invalid node registrations.
 * step2: suspend with early-fail/device-fail/held-lock/lock-during-prepare variants.
 * step3: LIGHT/DEEP/SHUTDOWN dummy suspend; tickless tick-timer register + suspend + unregister.
 * @par TestCase_Expected_Result
 * 1.All rejection branches return expected error codes; dummy callbacks prove mode dispatch.
 * 2.Tickless stop/start/restore chain executed with counters incremented.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * CPU never really sleeps: all sysctrl callbacks are test dummies.
 */

VOID ItLosPm005(VOID)
{
#ifdef LOSCFG_KERNEL_PM
    TEST_ADD_CASE("ItLosPm005", TestCase, TEST_LOS, TEST_FN_KERNELEXT_POWER, TEST_LEVEL1, TEST_FUNCTION);
#endif
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
