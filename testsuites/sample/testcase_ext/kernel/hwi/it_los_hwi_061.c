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
#include "it_los_hwi.h"

#if defined(LOSCFG_ARCH_RISCV) && defined(LOSCFG_RISCV_LCMP_CLIC) && defined(LOSCFG_ARCH_INTERRUPT_PREEMPTION)

#define HWI_NO_NEST_SPIN      2000
#define HWI_NO_NEST_PRIO_SAME 3

static volatile size_t g_noNestDepthA;
static volatile size_t g_noNestDepthB;
static volatile UINT32 g_noNestBNested;
static volatile UINT32 g_noNestBRunCount;

static VOID HwiNoNestB(VOID)
{
    g_noNestDepthB = IntActive();
    g_noNestBRunCount++;
    return;
}

static VOID HwiNoNestA(VOID)
{
    volatile UINT32 spin;

    g_noNestDepthA = IntActive();
    (VOID)LOS_HwiTrigger(HWI_NUM_TEST1);
    for (spin = 0; spin < HWI_NO_NEST_SPIN; spin++) {
    }
    g_noNestBNested = g_noNestBRunCount;
    return;
}

static UINT32 HwiNoNestRound(HWI_PRIOR_T prioA, HWI_PRIOR_T prioB)
{
    UINT32 ret;
    HWI_MODE_T mode = 0;

    g_noNestDepthA = 0;
    g_noNestDepthB = 0;
    g_noNestBNested = 0;
    g_noNestBRunCount = 0;

    ret = LOS_HwiCreate(HWI_NUM_TEST2, prioA, mode, (HWI_PROC_FUNC)HwiNoNestA, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiCreate(HWI_NUM_TEST1, prioB, mode, (HWI_PROC_FUNC)HwiNoNestB, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestHwiTrigger(HWI_NUM_TEST2);

    ICUNIT_GOTO_EQUAL(g_noNestDepthA, 1, (UINT32)g_noNestDepthA, EXIT);
    ICUNIT_GOTO_EQUAL(g_noNestBNested, 0, g_noNestBNested, EXIT);
    ICUNIT_GOTO_EQUAL(g_noNestBRunCount, 1, g_noNestBRunCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_noNestDepthB, 1, (UINT32)g_noNestDepthB, EXIT);

EXIT:
    TestHwiDelete(HWI_NUM_TEST1);
    TestHwiDelete(HWI_NUM_TEST2);
    return LOS_OK;
}

/* Summary: HwiTrigger (from a helper task); expects OK. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;

    ret = HwiNoNestRound(HWI_NO_NEST_PRIO_SAME, HWI_NO_NEST_PRIO_SAME);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = HwiNoNestRound(OS_HWI_PRIO_HIGHEST, OS_HWI_PRIO_LOWEST);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi061
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Same-priority and lower-priority interrupts do not nest into a running handler
 * @par TestCase_Pretreatment_Condition
 * the LCMP CLIC board with LOSCFG_ARCH_INTERRUPT_PREEMPTION enabled, task context.
 * @par TestCase_Test_Steps
 * step1: create two interrupts with equal priority; the first handler triggers the second and spins.
 * step2: repeat with the triggering interrupt at the highest priority and the triggered one at the lowest.
 * @par TestCase_Expected_Result
 * 1.in both rounds the second handler does not run while the first handler is active.
 * 2.in both rounds the second handler runs afterwards as the only active interrupt (IntActive() == 1), exactly once.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */
VOID ItLosHwi061(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosHwi061", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
