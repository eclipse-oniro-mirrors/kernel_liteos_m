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

#if defined(LOSCFG_ARCH_RISCV) && defined(LOSCFG_RISCV_LCMP_CLIC) && defined(LOSCFG_ARCH_INTERRUPT_PREEMPTION) && \
    defined(LOSCFG_HWI_PRE_POST_PROCESS) && defined(OS_TICK_INT_NUM)

#define HWI_TICK_SPIN_PERIODS 3
#define HWI_TICK_SPIN_CYCLES ((UINT64)OS_SYS_CLOCK * HWI_TICK_SPIN_PERIODS / LOSCFG_BASE_CORE_TICK_PER_SECOND)
#define HWI_TICK_DELAY_TICKS 3

static volatile size_t g_tickLowDepth;
static volatile UINT32 g_tickLowSawTick;
static volatile UINT32 g_tickHighTriggered;
static volatile UINT32 g_tickHighRunCount;
static volatile size_t g_tickHighDepth;

static VOID HwiTickHigh(VOID)
{
    g_tickHighDepth = IntActive();
    g_tickHighRunCount++;
    return;
}

static VOID HwiTickLow(VOID)
{
    UINT64 tickBefore;
    UINT64 cycleStart;

    g_tickLowDepth = IntActive();
    tickBefore = LOS_TickCountGet();
    cycleStart = LOS_SysCycleGet();
    while ((LOS_TickCountGet() == tickBefore) && ((LOS_SysCycleGet() - cycleStart) < HWI_TICK_SPIN_CYCLES)) {
    }
    g_tickLowSawTick = (LOS_TickCountGet() != tickBefore) ? TRUE : FALSE;
    return;
}

static VOID HwiTickPreHook(HWI_HANDLE_T hwiNum)
{
    if ((hwiNum == OS_TICK_INT_NUM) && (g_tickHighTriggered == FALSE)) {
        g_tickHighTriggered = TRUE;
        (VOID)LOS_HwiTrigger(HWI_NUM_TEST);
    }
    return;
}

/* Summary: HwiCreate/HwiEnable/HwiPreHookReg(HWI_NUM_TEST2); expects OK, g_tickLowDepth=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    HWI_MODE_T mode = 0;

    g_tickLowDepth = 0;
    g_tickLowSawTick = FALSE;
    g_tickHighTriggered = FALSE;
    g_tickHighRunCount = 0;
    g_tickHighDepth = 0;

    ret = LOS_HwiCreate(HWI_NUM_TEST2, OS_HWI_PRIO_LOWEST, mode, (HWI_PROC_FUNC)HwiTickLow, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiCreate(HWI_NUM_TEST, OS_HWI_PRIO_HIGHEST, mode, (HWI_PROC_FUNC)HwiTickHigh, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    TestHwiTrigger(HWI_NUM_TEST2);
    ICUNIT_GOTO_EQUAL(g_tickLowDepth, 1, (UINT32)g_tickLowDepth, EXIT);
    ICUNIT_GOTO_EQUAL(g_tickLowSawTick, TRUE, g_tickLowSawTick, EXIT);
    ICUNIT_GOTO_EQUAL(g_tickHighRunCount, 0, g_tickHighRunCount, EXIT);

    LOS_HwiPreHookReg(HwiTickPreHook);
    ret = LOS_TaskDelay(HWI_TICK_DELAY_TICKS);
    LOS_HwiPreHookReg(NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_tickHighTriggered, TRUE, g_tickHighTriggered, EXIT);
    ICUNIT_GOTO_EQUAL(g_tickHighRunCount, 1, g_tickHighRunCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_tickHighDepth, 1, (UINT32)g_tickHighDepth, EXIT);

EXIT:
    TestHwiDelete(HWI_NUM_TEST);
    TestHwiDelete(HWI_NUM_TEST2);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi062
 * @par TestCase_TestCase_Type
 * Function test
 * @brief The tick interrupt preempts a lower-priority handler but is itself never preempted
 * @par TestCase_Pretreatment_Condition
 * the LCMP CLIC board with LOSCFG_ARCH_INTERRUPT_PREEMPTION and
 * LOSCFG_HWI_PRE_POST_PROCESS enabled, task context.
 * @par TestCase_Test_Steps
 * step1: a lowest-priority handler spins until the tick count advances or three tick periods pass.
 * step2: a pre hook pends a highest-priority interrupt while the tick interrupt is dispatched.
 * @par TestCase_Expected_Result
 * 1.the tick count advances while the low-priority handler is still running (tick nested into it).
 * 2.the highest-priority handler runs after the tick handler finished, as the only active interrupt (IntActive() == 1).
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */
VOID ItLosHwi062(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosHwi062", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
