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

#ifdef LOSCFG_HWI_WITH_ARG

static volatile UINT32 g_withArgHit;
static volatile VOID *g_withArgDevId;

/* Static: the ARG_TWO dispatcher dereferences it at IRQ time (no copy). */
static HwiIrqParam g_irqParam045;
static volatile INT32 g_withArgSwIrq;

#ifdef LOSCFG_HWI_ARG_TWO
/* TWO contract: the handler runs as handler(swIrq, pDevId). */
static VOID HwiF01WithArg(INT32 swIrq, VOID *pDevId)
{
    TestHwiClear(HWI_NUM_TEST);
    g_withArgHit++;
    g_withArgSwIrq = swIrq;
    g_withArgDevId = pDevId;
    return;
}
#else
/* Historical contract: the handler runs as handler(pDevId). */
static VOID HwiF01WithArg(VOID *arg)
{
    TestHwiClear(HWI_NUM_TEST);
    g_withArgHit++;
    g_withArgDevId = arg;
    return;
}
#endif

static VOID HwiEoiCleaner(VOID *arg)
{
    (VOID)arg;
    TestHwiClear(HWI_NUM_TEST);
}

/* Summary: HwiCreate/HwiSetAffinity/HwiDelete; expects OK/(UINTPTR)expectedDevId/(UINTPTR)NULL, g_withArgHit=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    HWI_PRIOR_T hwiPrio = 2;
    HWI_MODE_T mode = 0;
    VOID *expectedDevId = (VOID *)0x1234;
    HwiIrqParam *irqParam = &g_irqParam045;

    (void)memset_s(&g_irqParam045, sizeof(HwiIrqParam), 0, sizeof(HwiIrqParam));
    /* swIrq is delivered verbatim only in the TWO form; set in both. */
    g_irqParam045.swIrq = (INT32)HWI_NUM_TEST;
    g_irqParam045.pDevId = expectedDevId;

    g_withArgHit = 0;
    g_withArgDevId = NULL;
    g_withArgSwIrq = -1;

    /* 1) Create with irqParam: dispatches in the configured contract. */
    ret = LOS_HwiCreate(HWI_NUM_TEST, hwiPrio, mode, (HWI_PROC_FUNC)HwiF01WithArg, irqParam);
    #ifdef LOSCFG_KERNEL_SMP
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
    #endif
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 2) Trigger and verify the delivered args match the contract. */
    TestHwiTrigger(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(g_withArgHit, 1, g_withArgHit, EXIT);
#ifdef LOSCFG_HWI_ARG_TWO
    ICUNIT_GOTO_EQUAL(g_withArgSwIrq, (INT32)HWI_NUM_TEST, g_withArgSwIrq, EXIT);
#endif
    ICUNIT_GOTO_EQUAL((UINTPTR)g_withArgDevId, (UINTPTR)expectedDevId, (UINTPTR)g_withArgDevId, EXIT);

    /* 3) Delete, then re-create with pDevId == NULL.
     * TWO contract: registerInfo points at the irqParam copy, so swIrq and
     * pDevId (NULL) are both delivered and checked. Single-arg contract: the
     * kernel passes no argument at all when pDevId is NULL, so the handler's
     * parameter is not an API output and is not checked. */
    ret = LOS_HwiDelete(HWI_NUM_TEST, irqParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    g_withArgHit = 0;
    g_withArgDevId = NULL;
    g_withArgSwIrq = -1;
    g_irqParam045.pDevId = NULL;

    ret = LOS_HwiCreate(HWI_NUM_TEST, hwiPrio, mode, (HWI_PROC_FUNC)HwiF01WithArg, irqParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    TestHwiTrigger(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(g_withArgHit, 1, g_withArgHit, EXIT);
#ifdef LOSCFG_HWI_ARG_TWO
    ICUNIT_GOTO_EQUAL(g_withArgSwIrq, (INT32)HWI_NUM_TEST, g_withArgSwIrq, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)g_withArgDevId, (UINTPTR)NULL, (UINTPTR)g_withArgDevId, EXIT);
#endif

    /* 4) Delete and verify handler no longer fires. */
    ret = LOS_HwiDelete(HWI_NUM_TEST, irqParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /*
     * Stand-in acks the carrier IRQ (a pending carrier storms the core);
     * registering it at all proves the delete freed the slot.
     */
    ret = LOS_HwiCreate(HWI_NUM_TEST, hwiPrio, mode, (HWI_PROC_FUNC)HwiEoiCleaner, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    g_withArgHit = 0;
    TestHwiTrigger(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(g_withArgHit, 0, g_withArgHit, EXIT);

    ret = LOS_HwiDelete(HWI_NUM_TEST, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    return LOS_OK;

EXIT:
    TestHwiDelete(HWI_NUM_TEST);
    return LOS_OK;
}

VOID ItLosHwi045(VOID)
{
    TEST_ADD_CASE("ItLosHwi045", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL3, TEST_FUNCTION);
}
#endif
