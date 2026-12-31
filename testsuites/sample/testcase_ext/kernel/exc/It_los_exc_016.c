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

#include "it_los_exc.h"

#if (LOS_KERNEL_TEST_MANUAL == 1) && defined(LOSCFG_ARCH_RISCV) && defined(LOSCFG_RISCV_LCMP_CLIC) && \
    defined(LOSCFG_ARCH_INTERRUPT_PREEMPTION)

static VOID Exc016ExcHook(UINT32 type, EXC_CONTEXT_TYPE *context)
{
    (VOID)context;
    PRINTF("[EXC-TEST016] exc hook entered, type=%u, irq nesting count=%u\n", type, (UINT32)IntActive());
}

static VOID Exc016HwiHigh(VOID)
{
    *(volatile UINT32 *)0 = 0xDEAD;
}

static VOID Exc016HwiLow(VOID)
{
    (VOID)LOS_HwiTrigger(HWI_NUM_TEST);
    return;
}

/* Summary: ExcRegHook(Exc016ExcHook); expects OK. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    HWI_MODE_T mode = 0;

    ret = LOS_HwiCreate(HWI_NUM_TEST2, OS_HWI_PRIO_LOWEST, mode, (HWI_PROC_FUNC)Exc016HwiLow, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiCreate(HWI_NUM_TEST, OS_HWI_PRIO_HIGHEST, mode, (HWI_PROC_FUNC)Exc016HwiHigh, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_ExcRegHook(Exc016ExcHook);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    PRINTF("[EXC-TEST016] triggering fault inside a nested interrupt...\n");
    TestHwiTrigger(HWI_NUM_TEST2);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_EXC
 * @par TestCase_Number
 * ItLosExc016
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Exception raised inside a nested interrupt handler
 * @par TestCase_Pretreatment_Condition
 * the LCMP CLIC board with LOSCFG_ARCH_INTERRUPT_PREEMPTION enabled.
 * @par TestCase_Test_Steps
 * step1: create a lowest-priority interrupt that triggers a highest-priority one, which faults
 *        with a wild store to NULL.
 * step2: LOS_ExcRegHook(excHook) is registered before the trigger.
 * @par TestCase_Expected_Result
 * 1. exc hook entered with type=7 and irq nesting count=2 (fault happened inside the nested handler).
 * 2. system hangs in while(1), watchdog reboots later.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * false
 * @par TestCase_Remark
 * DESTRUCTIVE/NON-RETURNING: needs LOS_KERNEL_TEST_MANUAL.
 */
VOID ItLosExc016(VOID)
{
    TEST_ADD_CASE("ItLosExc016", Testcase, TEST_LOS, TEST_FN_KERNEL_EXC, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
