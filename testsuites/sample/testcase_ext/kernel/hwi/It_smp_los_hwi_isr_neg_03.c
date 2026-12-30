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
#include "It_smp_hwi.h"
#ifdef LOSCFG_KERNEL_SMP

static volatile UINT32 g_isrRet = 0;
static volatile UINT32 g_eventId = 0;

static VOID HwiF03(UINT32 arg)
{
    TestHwiClear(HWI_NUM_TEST);
    g_isrRet = LOS_EventRead((EVENT_CB_S *)g_eventId, 0x1, LOS_WAITMODE_AND, 0);
}

/* Summary: HwiCreate/HwiSetAffinity(HWI_NUM_TEST); expects OK, g_isrRet!=LOS_OK. */
static UINT32 Testcase(void)
{
    UINT32 ret;
    EVENT_CB_S eventId;

    (void)memset_s(&eventId, sizeof(eventId), 0, sizeof(eventId));
    ret = LOS_EventInit(&eventId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    g_eventId = (UINT32)(uintptr_t)&eventId;

    TestHwiClear(HWI_NUM_TEST);
    ret = LOS_HwiCreate(HWI_NUM_TEST, 1, 0, (HWI_PROC_FUNC)HwiF03, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    TestHwiTrigger(HWI_NUM_TEST);
    ICUNIT_ASSERT_NOT_EQUAL(g_isrRet, LOS_OK, g_isrRet);

    TestHwiDelete(HWI_NUM_TEST);
    (void)LOS_EventDestroy(&eventId);
    return LOS_OK;
}

VOID ItSmpLosHwiIsrNeg03(void)
{
    TEST_ADD_CASE("ItSmpLosHwiIsrNeg03", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
#endif

