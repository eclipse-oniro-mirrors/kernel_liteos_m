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

/*
 * Description: cppsupport test case 001
 */

#include "osTest.h"
#include "It_los_cppsupport.h"

/* ItLosCppsupport001: NO_SCATTER executes every .init_array entry once, in
 * table order, and returns LOS_OK. Uses a synthetic array - LOS_CppSystemInit
 * takes caller-supplied bounds, so the walk is unit-testable without touching
 * the real constructor table. */

static volatile UINT32 g_cppOrder;
static volatile UINT32 g_cppStep1;
static volatile UINT32 g_cppStep2;
static volatile UINT32 g_cppStep3;

static VOID CppStep1(VOID)
{
    g_cppStep1 = ++g_cppOrder;
}

static VOID CppStep2(VOID)
{
    g_cppStep2 = ++g_cppOrder;
}

static VOID CppStep3(VOID)
{
    g_cppStep3 = ++g_cppOrder;
}

/* Summary: CppSystemInit((UINTPTR); expects OK, g_cppStep1=1. */
static UINT32 TestCase(VOID)
{
    UINTPTR array[3];
    INT32 ret;

    g_cppOrder = 0;
    g_cppStep1 = 0;
    g_cppStep2 = 0;
    g_cppStep3 = 0;

    array[0] = (UINTPTR)CppStep1;
    array[1] = (UINTPTR)CppStep2;
    array[2] = (UINTPTR)CppStep3;

#ifdef LOSCFG_OBSOLETE_API
    ret = LOS_CppSystemInit((UINTPTR)&array[0], (UINTPTR)&array[3]);
#else
    ret = LOS_CppSystemInit((UINTPTR)&array[0], (UINTPTR)&array[3], NO_SCATTER);
#endif
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* all entries ran, exactly once each, in table order */
    ICUNIT_ASSERT_EQUAL(g_cppStep1, 1, g_cppStep1);
    ICUNIT_ASSERT_EQUAL(g_cppStep2, 2, g_cppStep2);
    ICUNIT_ASSERT_EQUAL(g_cppStep3, 3, g_cppStep3);
    ICUNIT_ASSERT_EQUAL(g_cppOrder, 3, g_cppOrder);

    return LOS_OK;
}

VOID ItLosCppsupport001(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosCppsupport001", TestCase, TEST_LOS, TEST_FN_KERNELEXT_CPPSUPPORT,
                  TEST_LEVEL0, TEST_FUNCTION);
}
