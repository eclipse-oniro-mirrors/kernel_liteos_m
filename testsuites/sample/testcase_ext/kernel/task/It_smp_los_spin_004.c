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
#include "It_los_task.h"
#ifdef LOSCFG_KERNEL_SMP

static SPIN_LOCK_S g_spinLock;
static volatile UINT32 g_isrCnt = 0;

static VOID HwiF04(UINT32 arg)
{
    TestHwiClear(HWI_NUM_TEST);
    g_isrCnt = g_isrCnt + 1;
}

/* Summary: SpinUnlockRestore(&g_spinLock); expects OK, g_isrCnt=0. */
static UINT32 Testcase(void)
{
    UINT32 ret, intSave;

    LOS_SpinInit(&g_spinLock);
    g_isrCnt = 0;
    TestHwiClear(HWI_NUM_TEST);
    ret = LOS_HwiCreate(HWI_NUM_TEST, 1, 0, (HWI_PROC_FUNC)HwiF04, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#ifdef LOSCFG_KERNEL_SMP
    ret = LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    LOS_SpinLockSave(&g_spinLock, &intSave);
    TestHwiTrigger(HWI_NUM_TEST);
    if (g_isrCnt != 0) {
        LOS_SpinUnlockRestore(&g_spinLock, intSave);
        TestHwiDelete(HWI_NUM_TEST);
        ICUNIT_ASSERT_EQUAL(g_isrCnt, 0, g_isrCnt);
        return LOS_OK;
    }
    LOS_SpinUnlockRestore(&g_spinLock, intSave);
    TestHwiTrigger(HWI_NUM_TEST);
    TestHwiDelete(HWI_NUM_TEST);
    ICUNIT_ASSERT_EQUAL(g_isrCnt, 2, g_isrCnt);
    return LOS_OK;
}

VOID ItSmpLosSpin004(void)
{
    TEST_ADD_CASE("ItSmpLosSpin004", Testcase, TEST_LOS, TEST_FN_KERNEL_TASKMGMT, TEST_LEVEL1, TEST_FUNCTION);
}
#endif

