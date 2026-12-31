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

#if defined(LOSCFG_PLATFORM_HI3322) && defined(LOSCFG_RISCV_LCMP_CLIC) && \
    defined(LOSCFG_ARCH_INTERRUPT_PREEMPTION)

#define HWI_STACK_PATTERN     0xA5A5A5A5U
#define HWI_STACK_GUARD_SHIFT 2
#define HWI_STACK_PRIO_MID    3

extern CHAR __int_stack_start;
extern CHAR __irq_stack_top;

static VOID HwiMarkHigh(VOID)
{
    return;
}

static VOID HwiMarkMid(VOID)
{
    (VOID)LOS_HwiTrigger(HWI_NUM_TEST);
    return;
}

static VOID HwiMarkLow(VOID)
{
    (VOID)LOS_HwiTrigger(HWI_NUM_TEST1);
    return;
}

/* Summary: HwiCreate/HwiEnable(HWI_NUM_TEST2); expects OK/TRUE. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 intSave;
    UINT32 stackSize;
    UINT32 guardSize;
    UINT32 usedSize = 0;
    HWI_MODE_T mode = 0;
    volatile UINT32 *word = NULL;
    UINT32 *stackStart = (UINT32 *)(UINTPTR)&__int_stack_start;
    UINT32 *stackTop = (UINT32 *)(UINTPTR)&__irq_stack_top;

    stackSize = (UINT32)((UINTPTR)stackTop - (UINTPTR)stackStart);
    guardSize = stackSize >> HWI_STACK_GUARD_SHIFT;

    ret = LOS_HwiCreate(HWI_NUM_TEST2, OS_HWI_PRIO_LOWEST, mode, (HWI_PROC_FUNC)HwiMarkLow, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiCreate(HWI_NUM_TEST1, HWI_STACK_PRIO_MID, mode, (HWI_PROC_FUNC)HwiMarkMid, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiCreate(HWI_NUM_TEST, OS_HWI_PRIO_HIGHEST, mode, (HWI_PROC_FUNC)HwiMarkHigh, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    intSave = LOS_IntLock();
    for (word = stackStart; word < stackTop; word++) {
        *word = HWI_STACK_PATTERN;
    }
    LOS_IntRestore(intSave);

    TestHwiTrigger(HWI_NUM_TEST2);

    intSave = LOS_IntLock();
    for (word = stackStart; word < stackTop; word++) {
        if (*word != HWI_STACK_PATTERN) {
            usedSize = (UINT32)((UINTPTR)stackTop - (UINTPTR)word);
            break;
        }
    }
    LOS_IntRestore(intSave);

    PRINTK("irq stack high-water mark: %u of %u bytes\n", usedSize, stackSize);

    ICUNIT_GOTO_EQUAL((usedSize != 0), TRUE, usedSize, EXIT);
    ICUNIT_GOTO_EQUAL(((usedSize + guardSize) <= stackSize), TRUE, usedSize, EXIT);

EXIT:
    TestHwiDelete(HWI_NUM_TEST);
    TestHwiDelete(HWI_NUM_TEST1);
    TestHwiDelete(HWI_NUM_TEST2);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi063
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Interrupt stack usage under three-level interrupt nesting
 * @par TestCase_Pretreatment_Condition
 * the wearable SoC (linker symbols __int_stack_start / __irq_stack_top), task context.
 * @par TestCase_Test_Steps
 * step1: fill the interrupt stack with a pattern while interrupts are locked.
 * step2: run a three-level nested interrupt (priority 6 / 3 / 0).
 * step3: scan the interrupt stack for the lowest overwritten word and derive the high-water mark.
 * @par TestCase_Expected_Result
 * 1.the interrupt stack was used.
 * 2.at least one quarter of the interrupt stack is still untouched, i.e. nesting did not overflow it.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */
VOID ItLosHwi063(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosHwi063", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
