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

#include "It_smp_hwi.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/*
 * Ported from liteos_a testsuites hwi It_smp_*.c.
 * Adaptations: LOSCFG_KERNEL_SMP body gate (UP builds compile an empty
 * registration stub); HalIrqSetAffinity -> LOS_HwiSetAffinity (public API,
 * GICv2 ITARGETSR byte write = liteos_a gic_v2.c:63 semantics);
 * TEST_HwiClear/TEST_HwiDelete -> TestHwiClear/TestHwiDelete; atomic
 * counter arg cast. Shared helpers live in osTest.c.
 */
#ifdef LOSCFG_KERNEL_SMP

#ifdef LOSCFG_KERNEL_SMP
static UINT32 g_szId[LOSCFG_KERNEL_CORE_NUM] = {0};
static VOID SwtmrF01(void)
{
    (VOID)LOS_AtomicInc((Atomic *)&g_testCount);
}
static VOID HwiF01(void)
{
    UINT32 ret;
    TestHwiClear(HWI_NUM_TEST);
    ret = LOS_SwtmrStart(g_szId[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestDumpCpuid();
    return;
EXIT:
    LOS_HwiDelete(HWI_NUM_TEST, NULL);
    LOS_HwiDelete(HWI_NUM_TEST1, NULL);
    LOS_HwiDelete(HWI_NUM_TEST2, NULL);
    LOS_HwiDelete(HWI_NUM_TEST3, NULL);
    LOS_SwtmrDelete(g_szId[0]);
    LOS_SwtmrDelete(g_szId[1]);
    return;
}
static VOID HwiF02(void)
{
    UINT32 ret;
    TestHwiClear(HWI_NUM_TEST1);
    ret = LOS_SwtmrStart(g_szId[1]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestDumpCpuid();
    return;
EXIT:
    LOS_HwiDelete(HWI_NUM_TEST, NULL);
    LOS_HwiDelete(HWI_NUM_TEST1, NULL);
    LOS_HwiDelete(HWI_NUM_TEST2, NULL);
    LOS_HwiDelete(HWI_NUM_TEST3, NULL);
    LOS_SwtmrDelete(g_szId[0]);
    LOS_SwtmrDelete(g_szId[1]);
    return;
}
static VOID HwiF03(void)
{
    UINT32 ret;
    TestHwiClear(HWI_NUM_TEST2);
    ret = LOS_SwtmrStop(g_szId[1]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestDumpCpuid();
    return;
EXIT:
    LOS_HwiDelete(HWI_NUM_TEST, NULL);
    LOS_HwiDelete(HWI_NUM_TEST1, NULL);
    LOS_HwiDelete(HWI_NUM_TEST2, NULL);
    LOS_HwiDelete(HWI_NUM_TEST3, NULL);
    LOS_SwtmrDelete(g_szId[0]);
    LOS_SwtmrDelete(g_szId[1]);
    return;
}
static VOID HwiF04(void)
{
    UINT32 ret;
    TestHwiClear(HWI_NUM_TEST3);
    ret = LOS_SwtmrStop(g_szId[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestDumpCpuid();
    return;
EXIT:
    LOS_HwiDelete(HWI_NUM_TEST, NULL);
    LOS_HwiDelete(HWI_NUM_TEST1, NULL);
    LOS_HwiDelete(HWI_NUM_TEST2, NULL);
    LOS_HwiDelete(HWI_NUM_TEST3, NULL);
    LOS_SwtmrDelete(g_szId[0]);
    LOS_SwtmrDelete(g_szId[1]);
    return;
}
/* Summary: HwiCreate/HwiSetAffinity/HwiSendIpi/HwiDelete(HWI_NUM_TEST); expects OK. */
static UINT32 Testcase(void)
{
    UINT32 ret, i;

    g_testCount = 0;
    g_testPeriod = 10; // 10, Timeout interval of a periodic software timer.

    ret = LOS_SWTMR_CREATE(g_testPeriod, LOS_SWTMR_MODE_PERIOD, (SWTMR_PROC_FUNC)SwtmrF01, &g_szId[0], 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_SWTMR_CREATE(g_testPeriod, LOS_SWTMR_MODE_PERIOD, (SWTMR_PROC_FUNC)SwtmrF01, &g_szId[1], 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_HwiCreate(HWI_NUM_TEST, 1, 0, (HWI_PROC_FUNC)HwiF01, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid())); // current cpu

    ret = LOS_HwiCreate(HWI_NUM_TEST1, 1, 0, (HWI_PROC_FUNC)HwiF02, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST1, CPUID_TO_AFFI_MASK((ArchCurrCpuid() + 1) % LOSCFG_KERNEL_CORE_NUM)); // other cpu

    ret = LOS_HwiCreate(HWI_NUM_TEST2, 1, 0, (HWI_PROC_FUNC)HwiF03, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST2, CPUID_TO_AFFI_MASK(ArchCurrCpuid())); // current cpu

    ret = LOS_HwiCreate(HWI_NUM_TEST3, 1, 0, (HWI_PROC_FUNC)HwiF04, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST3, CPUID_TO_AFFI_MASK((ArchCurrCpuid() + 1) % LOSCFG_KERNEL_CORE_NUM)); // other cpu

    for (i = 0; i < LOOP; i++) {
#ifndef TEST1980
        TestHwiTrigger(HWI_NUM_TEST1); // start swtmrs
        TestHwiTrigger(HWI_NUM_TEST);
#else
        (VOID)LOS_HwiSendIpi(HWI_NUM_TEST1, CPUID_TO_AFFI_MASK((ArchCurrCpuid() + 1) % LOSCFG_KERNEL_CORE_NUM));
        (VOID)LOS_HwiSendIpi(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
#endif
        LOS_TaskDelay(g_testPeriod + 1);

        ICUNIT_GOTO_EQUAL(g_testCount, 2 * (i + 1), g_testCount, EXIT); // 2 * (i + 1),Compared to the expected value.
#ifndef TEST1980
        TestHwiTrigger(HWI_NUM_TEST3); // stop swtmrs
        TestHwiTrigger(HWI_NUM_TEST2);
#else
        (VOID)LOS_HwiSendIpi(HWI_NUM_TEST3, CPUID_TO_AFFI_MASK((ArchCurrCpuid() + 1) % LOSCFG_KERNEL_CORE_NUM));
        (VOID)LOS_HwiSendIpi(HWI_NUM_TEST2, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
#endif
        LOS_TaskDelay(g_testPeriod + 1);
        ICUNIT_GOTO_EQUAL(g_testCount, 2 * (i + 1), g_testCount, EXIT); // 2 * (i + 1),Compared to the expected value.
    }
EXIT:
    ret = LOS_HwiDelete(HWI_NUM_TEST, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiDelete(HWI_NUM_TEST1, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiDelete(HWI_NUM_TEST2, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiDelete(HWI_NUM_TEST3, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SwtmrDelete(g_szId[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrDelete(g_szId[1]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    return LOS_OK;
}

#endif /* LOSCFG_KERNEL_SMP */

VOID ItSmpLosHwi011(VOID)
{
#ifdef LOSCFG_KERNEL_SMP
                TEST_ADD_CASE("ItSmpLosHwi011", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
#endif
#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
