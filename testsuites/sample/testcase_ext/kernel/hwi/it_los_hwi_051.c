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
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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
#include "it_los_hwi.h"

static VOID HwiF01(VOID)
{
    TestHwiClear(HWI_NUM_TEST);
    g_testCount++;
}

#ifndef LOSCFG_PLATFORM_WS63_M
static UINT32 HwiSetPriorityFail(HWI_HANDLE_T hwiNum, HWI_PRIOR_T priority)
{
    (VOID)hwiNum;
    (VOID)priority;
    return LOS_NOK;
}
#endif

/* Summary: HwiCreate/HwiSetAffinity/HwiOpsGet(HWI_NUM_TEST); expects OK/HWI_PRIO_INVALID/LOS_NOK, g_testCount 0. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    HWI_MODE_T mode = 0;

    g_testCount = 0;
    (VOID)TestHwiDelete(HWI_NUM_TEST);

#ifdef LOSCFG_PLATFORM_WS63_M
    ret = LOS_HwiCreate(HWI_NUM_TEST, 7, mode, (HWI_PROC_FUNC)HwiF01, NULL); // 7 = PLIC_PRIO_LEVELS
    #ifdef LOSCFG_KERNEL_SMP
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
    #endif
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_HWI_PRIO_INVALID, ret);
#else
    {
        HwiControllerOps *ops = LOS_HwiOpsGet();
        UINT32 (*origSetPri)(HWI_HANDLE_T, HWI_PRIOR_T) = ops->setIrqPriority;
        HWI_PRIOR_T hwiPrio = 3; // 3, valid priority.

        ops->setIrqPriority = HwiSetPriorityFail;
        ret = LOS_HwiCreate(HWI_NUM_TEST, hwiPrio, mode, (HWI_PROC_FUNC)HwiF01, NULL);
        #ifdef LOSCFG_KERNEL_SMP
        (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
        #endif
        ops->setIrqPriority = origSetPri;
        ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);
    }
#endif

    ret = LOS_HwiCreate(HWI_NUM_TEST, 3, mode, (HWI_PROC_FUNC)HwiF01, NULL); // 3, valid priority.
    #ifdef LOSCFG_KERNEL_SMP
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
    #endif
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiDisable(HWI_NUM_TEST);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    TestHwiDelete(HWI_NUM_TEST);
    ICUNIT_ASSERT_EQUAL(g_testCount, 0, g_testCount);

    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi051
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_HwiCreate setIrqPriority failure rollback path
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: (the board) LOS_HwiCreate(HWI_NUM_TEST, 7, ...) out-of-range priority;
 *        (the emulated arm) swap ops->setIrqPriority to a failing stub via LOS_HwiOpsGet
 * step2: re-create the same irq num with valid priority (proves rollback cleanup)
 * step3: delete the irq and verify no real interrupt dispatched
 * @par TestCase_Expected_Result
 * 1. first create fails (the board: LOS_ERRNO_HWI_PRIO_INVALID / the emulated arm stub: LOS_NOK)
 * 2. second create returns LOS_OK (no ALREADY_CREATED residue)
 * 3. g_testCount stays 0 (no real IRQ dispatched)
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */
VOID ItLosHwi051(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosHwi051", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
