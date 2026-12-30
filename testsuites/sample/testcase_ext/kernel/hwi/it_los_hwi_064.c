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

#define HWI_PEND_SEQ_LEN   2
#define HWI_PEND_SEQ_HIGH  1
#define HWI_PEND_SEQ_LOW   2

static volatile size_t g_pendHighDepth;
static volatile size_t g_pendLowDepth;
static volatile UINT32 g_pendHighRunCount;
static volatile UINT32 g_pendLowRunCount;
static volatile UINT32 g_pendSeq[HWI_PEND_SEQ_LEN];
static volatile UINT32 g_pendSeqCount;

static VOID HwiPendRecord(UINT32 step)
{
    if (g_pendSeqCount < HWI_PEND_SEQ_LEN) {
        g_pendSeq[g_pendSeqCount] = step;
    }
    g_pendSeqCount++;
}

static VOID HwiPendHigh(VOID)
{
    g_pendHighDepth = IntActive();
    g_pendHighRunCount++;
    HwiPendRecord(HWI_PEND_SEQ_HIGH);
    return;
}

static VOID HwiPendLow(VOID)
{
    g_pendLowDepth = IntActive();
    g_pendLowRunCount++;
    HwiPendRecord(HWI_PEND_SEQ_LOW);
    return;
}

/* Summary: HwiCreate/HwiEnable/HwiTrigger(HWI_NUM_TEST2); expects OK, g_pendHighRunCount=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 index;
    UINT32 intSave;
    HWI_MODE_T mode = 0;
    const UINT32 expectSeq[HWI_PEND_SEQ_LEN] = { HWI_PEND_SEQ_HIGH, HWI_PEND_SEQ_LOW };

    g_pendHighDepth = 0;
    g_pendLowDepth = 0;
    g_pendHighRunCount = 0;
    g_pendLowRunCount = 0;
    g_pendSeqCount = 0;
    for (index = 0; index < HWI_PEND_SEQ_LEN; index++) {
        g_pendSeq[index] = 0;
    }

    ret = LOS_HwiCreate(HWI_NUM_TEST2, OS_HWI_PRIO_LOWEST, mode, (HWI_PROC_FUNC)HwiPendLow, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiCreate(HWI_NUM_TEST, OS_HWI_PRIO_HIGHEST, mode, (HWI_PROC_FUNC)HwiPendHigh, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* Pend both interrupts before the core can take either of them. Both handlers
     * have finished by the time the interrupt state is restored. */
    intSave = LOS_IntLock();
    (VOID)LOS_HwiEnable(HWI_NUM_TEST);
    (VOID)LOS_HwiEnable(HWI_NUM_TEST2);
    (VOID)LOS_HwiTrigger(HWI_NUM_TEST);
    (VOID)LOS_HwiTrigger(HWI_NUM_TEST2);
    LOS_IntRestore(intSave);

    ICUNIT_GOTO_EQUAL(g_pendHighRunCount, 1, g_pendHighRunCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_pendLowRunCount, 1, g_pendLowRunCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_pendHighDepth, 1, (UINT32)g_pendHighDepth, EXIT);
    ICUNIT_GOTO_EQUAL(g_pendLowDepth, 1, (UINT32)g_pendLowDepth, EXIT);
    ICUNIT_GOTO_EQUAL(g_pendSeqCount, HWI_PEND_SEQ_LEN, g_pendSeqCount, EXIT);
    for (index = 0; index < HWI_PEND_SEQ_LEN; index++) {
        ICUNIT_GOTO_EQUAL(g_pendSeq[index], expectSeq[index], g_pendSeq[index], EXIT);
    }
    ICUNIT_GOTO_EQUAL(IntActive(), 0, (UINT32)IntActive(), EXIT);

EXIT:
    TestHwiDelete(HWI_NUM_TEST);
    TestHwiDelete(HWI_NUM_TEST2);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi064
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Two interrupts pended together are served highest priority first, the other one afterwards, without nesting
 * @par TestCase_Pretreatment_Condition
 * the LCMP CLIC board with LOSCFG_ARCH_INTERRUPT_PREEMPTION enabled, task context.
 * @par TestCase_Test_Steps
 * step1: create a highest-priority interrupt and a lowest-priority interrupt.
 * step2: with interrupts locked, enable and trigger both, then restore the interrupt state.
 * @par TestCase_Expected_Result
 * 1.the highest-priority handler runs first and the lowest-priority handler runs after it, each exactly once.
 * 2.neither handler is nested into the other: IntActive() is 1 in both of them.
 * 3.IntActive() is 0 again after both handlers returned.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */
VOID ItLosHwi064(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosHwi064", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
