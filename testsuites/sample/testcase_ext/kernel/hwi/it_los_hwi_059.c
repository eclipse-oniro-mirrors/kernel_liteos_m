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

/* 仅在 LOSCFG_HWI_ENABLE_ON_CREATE 打开时编入; 仿真板(cortex-m NVIC): create 后不做显式使能直接软触发即派发 */
#if defined(LOSCFG_HWI_ENABLE_ON_CREATE) && defined(LOSCFG_ARCH_ARM) && defined(LOSCFG_CORTEX_M_NVIC)

static VOID HwiF059(VOID)
{
    g_testCount++;
}

/* 用例简要描述: LOSCFG_HWI_ENABLE_ON_CREATE 打开时, create 后未显式使能, 软触发即派发 */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    HWI_MODE_T mode = 0;
    HWI_PRIOR_T hwiPrio = 3; /* 3, valid priority. */

    g_testCount = 0;
    /* 前置防御: 清理 HWI_NUM_TEST 可能的历史残留(pending 位 + 登记项) */
    (VOID)LOS_HwiClear(HWI_NUM_TEST);
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    /* F-Pos: create 后不做显式使能, 无残留派发 */
    ret = LOS_HwiCreate(HWI_NUM_TEST, hwiPrio, mode, (HWI_PROC_FUNC)HwiF059, NULL);
    #ifdef LOSCFG_KERNEL_SMP
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
    #endif
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_testCount, 0, g_testCount, EXIT);

    /* F-Pos: 开关打开, create 内已解屏蔽, 软触发立即派发, ISR 计数一次 */
    ret = LOS_HwiTrigger(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_testCount, 1, g_testCount, EXIT);

    /* F-Pos: create 已使能, 其后显式 Disable/Enable 仍生效: 掩蔽期触发只 pending, 使能后派发 */
    ret = LOS_HwiDisable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiTrigger(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_testCount, 1, g_testCount, EXIT); /* still 1: masked line */
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_testCount, 2, g_testCount, EXIT); /* pending dispatched on enable */

    /* 清理: 掩蔽 + 删除, 无资源残留 */
    ret = LOS_HwiDisable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = TestHwiDelete(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    return LOS_OK;

EXIT:
    (VOID)LOS_HwiDisable(HWI_NUM_TEST);
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    return LOS_OK;
}

#endif /* LOSCFG_HWI_ENABLE_ON_CREATE && LOSCFG_ARCH_ARM && LOSCFG_CORTEX_M_NVIC */

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi059
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_HwiCreate/LOS_HwiTrigger/LOS_HwiEnable with HWI_ENABLE_ON_CREATE enabled
 * @par TestCase_Pretreatment_Condition
 * ARM Cortex-M NVIC board (the emulated arm), LOSCFG_HWI_ENABLE_ON_CREATE on. The case is compiled and
 * registered only when the switch is on.
 * @par TestCase_Test_Steps
 * step1: clear pending and delete leftovers of HWI_NUM_TEST, then create it without LOS_HwiEnable.
 * step2: trigger the line right after create, the handler runs once.
 * step3: disable + trigger keeps the count, enable delivers it, the count increases by one.
 * step4: disable + delete, no residue.
 * @par TestCase_Expected_Result
 * 1.All LOS_Hwi* calls return LOS_OK.
 * 2.g_testCount is 0 right after create, then 1 after the trigger following create.
 * 3.g_testCount stays 1 while the line is disabled, and 2 after the disable/trigger/enable cycle.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */
VOID ItLosHwi059(VOID) // IT_Layer_ModuleORFeature_No
{
#if defined(LOSCFG_HWI_ENABLE_ON_CREATE) && defined(LOSCFG_ARCH_ARM) && defined(LOSCFG_CORTEX_M_NVIC)
    TEST_ADD_CASE("ItLosHwi059", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL0, TEST_FUNCTION);
#endif
}
