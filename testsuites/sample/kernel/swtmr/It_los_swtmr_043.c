/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#include "osTest.h"
#include "It_los_swtmr.h"


#if defined(__RISC_V__) || defined(__XTENSA_LX6__) || defined(__CSKY_V2__)
#define HWI_NUM_INT12 HWI_NUM_TEST
#endif

static UINT32 g_testCount1 = 0;
static VOID Case1(UINTPTR arg)
{
    g_testCount1++;
    return;
}

static VOID Case2(VOID)
{
    UINT32 ret;
    UINT32 tick;
    TestHwiClear(HWI_NUM_INT12);
    g_testCount1++;

    ret = LOS_SwtmrStart(g_swtmrId1);
    ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_OK, ret);
    ret = LOS_SwtmrStop(g_swtmrId1);
    ICUNIT_ASSERT_EQUAL_VOID(ret, 0, ret);
    ret = LOS_SwtmrTimeGet(g_swtmrId1, &tick);
    ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_ERRNO_SWTMR_NOT_STARTED, ret);
    g_testCount1++;

    return;
}

/* Summary: LOS_SwtmrCreate(2t, period, aligned) + delete; expects LOS_OK. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    HWI_HANDLE_T hwiNum = HWI_NUM_INT12;
    g_testCount1 = 0;

    ret = LOS_SWTMR_CREATE(2, LOS_SWTMR_MODE_PERIOD | LOS_SWTMR_ALIGN_FLAG, Case1, &g_swtmrId1, 0xffff);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_HwiCreate(hwiNum, 1, 0, (HWI_PROC_FUNC)Case2, NULL);
#ifdef LOSCFG_KERNEL_SMP
        (VOID)LOS_HwiSetAffinity(hwiNum, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
#endif
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    TestHwiTrigger(hwiNum);

    ret = LOS_TaskDelay(1); // 1, set delay time.
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestHwiDelete(hwiNum);

EXIT:
    LOS_SwtmrDelete(g_swtmrId1);
    TestHwiDelete(hwiNum);
    return LOS_OK;
}

VOID ItLosSwtmr043(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosSwtmr043", Testcase, TEST_LOS, TEST_FN_KERNEL_SWTMR, TEST_LEVEL1, TEST_FUNCTION);
}

