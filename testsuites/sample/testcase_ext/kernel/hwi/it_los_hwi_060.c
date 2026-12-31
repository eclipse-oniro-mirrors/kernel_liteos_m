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

#define HWI_NEST_SEQ_LEN         5
#define HWI_NEST_SEQ_LOW_ENTER   1
#define HWI_NEST_SEQ_MID_ENTER   2
#define HWI_NEST_SEQ_HIGH_ENTER  3
#define HWI_NEST_SEQ_MID_EXIT    4
#define HWI_NEST_SEQ_LOW_EXIT    5
#define HWI_NEST_PRIO_MID        3

static volatile UINT32 g_nestSeq[HWI_NEST_SEQ_LEN];
static volatile UINT32 g_nestSeqCount;
static volatile size_t g_nestLowDepth;
static volatile size_t g_nestMidDepth;
static volatile size_t g_nestHighDepth;

static VOID HwiNestRecord(UINT32 step)
{
    if (g_nestSeqCount < HWI_NEST_SEQ_LEN) {
        g_nestSeq[g_nestSeqCount] = step;
    }
    g_nestSeqCount++;
}

static VOID HwiNestHigh(VOID)
{
    g_nestHighDepth = IntActive();
    HwiNestRecord(HWI_NEST_SEQ_HIGH_ENTER);
    return;
}

static VOID HwiNestMid(VOID)
{
    g_nestMidDepth = IntActive();
    HwiNestRecord(HWI_NEST_SEQ_MID_ENTER);
    (VOID)LOS_HwiTrigger(HWI_NUM_TEST);
    HwiNestRecord(HWI_NEST_SEQ_MID_EXIT);
    return;
}

static VOID HwiNestLow(VOID)
{
    g_nestLowDepth = IntActive();
    HwiNestRecord(HWI_NEST_SEQ_LOW_ENTER);
    (VOID)LOS_HwiTrigger(HWI_NUM_TEST1);
    HwiNestRecord(HWI_NEST_SEQ_LOW_EXIT);
    return;
}

/* Summary: HwiCreate/HwiEnable(HWI_NUM_TEST2); expects OK, g_nestLowDepth=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 index;
    HWI_MODE_T mode = 0;
    const UINT32 expectSeq[HWI_NEST_SEQ_LEN] = {
        HWI_NEST_SEQ_LOW_ENTER, HWI_NEST_SEQ_MID_ENTER, HWI_NEST_SEQ_HIGH_ENTER,
        HWI_NEST_SEQ_MID_EXIT, HWI_NEST_SEQ_LOW_EXIT
    };

    g_nestSeqCount = 0;
    g_nestLowDepth = 0;
    g_nestMidDepth = 0;
    g_nestHighDepth = 0;
    for (index = 0; index < HWI_NEST_SEQ_LEN; index++) {
        g_nestSeq[index] = 0;
    }

    ret = LOS_HwiCreate(HWI_NUM_TEST2, OS_HWI_PRIO_LOWEST, mode, (HWI_PROC_FUNC)HwiNestLow, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiCreate(HWI_NUM_TEST1, HWI_NEST_PRIO_MID, mode, (HWI_PROC_FUNC)HwiNestMid, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiCreate(HWI_NUM_TEST, OS_HWI_PRIO_HIGHEST, mode, (HWI_PROC_FUNC)HwiNestHigh, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestHwiTrigger(HWI_NUM_TEST2);

    ICUNIT_GOTO_EQUAL(g_nestLowDepth, 1, (UINT32)g_nestLowDepth, EXIT);
    ICUNIT_GOTO_EQUAL(g_nestMidDepth, 2, (UINT32)g_nestMidDepth, EXIT);
    ICUNIT_GOTO_EQUAL(g_nestHighDepth, 3, (UINT32)g_nestHighDepth, EXIT);
    ICUNIT_GOTO_EQUAL(g_nestSeqCount, HWI_NEST_SEQ_LEN, g_nestSeqCount, EXIT);
    for (index = 0; index < HWI_NEST_SEQ_LEN; index++) {
        ICUNIT_GOTO_EQUAL(g_nestSeq[index], expectSeq[index], g_nestSeq[index], EXIT);
    }
    ICUNIT_GOTO_EQUAL(IntActive(), 0, (UINT32)IntActive(), EXIT);

EXIT:
    TestHwiDelete(HWI_NUM_TEST);
    TestHwiDelete(HWI_NUM_TEST1);
    TestHwiDelete(HWI_NUM_TEST2);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi060
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Higher-priority interrupts nest inside a running lower-priority interrupt handler
 * @par TestCase_Pretreatment_Condition
 * the LCMP CLIC board with LOSCFG_ARCH_INTERRUPT_PREEMPTION enabled, task context.
 * @par TestCase_Test_Steps
 * step1: create three interrupts with priority 6 / 3 / 0; the 6 and the 3 handlers trigger the next one.
 * step2: trigger the priority-6 interrupt and record the handler order and the IntActive() depth of each handler.
 * @par TestCase_Expected_Result
 * 1.depth seen by the handlers is 1 / 2 / 3.
 * 2.order is low-enter, mid-enter, high, mid-exit, low-exit (nested execution, LIFO return).
 * 3.IntActive() is 0 again after the outermost handler returned.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */
VOID ItLosHwi060(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosHwi060", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
