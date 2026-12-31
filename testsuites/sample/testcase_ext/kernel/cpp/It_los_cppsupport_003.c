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
 * Description: cppsupport test case 003
 */

/* 003: BEFORE/AFTER_SCATTER stage filtering */

#include "osTest.h"
#include "It_los_cppsupport.h"

/* The three-argument (flag) form exists only when the obsolete API is disabled. */
#ifndef LOSCFG_OBSOLETE_API

/* ItLosCppsupport003: BEFORE_SCATTER / AFTER_SCATTER stage filtering - the
 * two-arg API this module replaced could not do this.
 *
 * LOS_CppSystemInit classifies each entry by the CONSTRUCTOR'S CODE ADDRESS
 * versus __fast_end (board.ld: end of the ITCM fast-resident region):
 *   - BEFORE_SCATTER runs only entries at/below __fast_end (fast region);
 *   - AFTER_SCATTER  runs only entries above it;
 *   - NO_SCATTER     runs everything.
 *
 * One fixture function is placed in ITCM via .nor.itcm.text (the SFC driver's
 * placement idiom, board.ld copies it with .itcm_resident) and one stays in
 * flash XIP, so both filter branches are exercised deterministically. */

/* 003: BEFORE/AFTER_SCATTER stage filtering */

/* board.ld absolute symbol: end of the ITCM fast region */
extern CHAR __fast_end;

#define CPP_TEST_ITCM_SECT __attribute__((section(".nor.itcm.text"), noinline))

static volatile UINT32 g_cppFastRan;
static volatile UINT32 g_cppSlowRan;

static CPP_TEST_ITCM_SECT VOID CppCtorFast(VOID)
{
    g_cppFastRan++;
}

static VOID CppCtorSlow(VOID)
{
    g_cppSlowRan++;
}

/* Summary: CppSystemInit((UINTPTR); expects OK/1, g_cppFastRan=1. */
static UINT32 TestCase(VOID)
{
    UINTPTR array[2];
    INT32 ret;

    ICUNIT_ASSERT_EQUAL(((UINTPTR)CppCtorFast <= (UINTPTR)&__fast_end), 1, (UINTPTR)CppCtorFast);
    ICUNIT_ASSERT_EQUAL(((UINTPTR)CppCtorSlow > (UINTPTR)&__fast_end), 1, (UINTPTR)CppCtorSlow);

    array[0] = (UINTPTR)CppCtorFast;
    array[1] = (UINTPTR)CppCtorSlow;

    /* BEFORE_SCATTER: only fast entry runs */
    g_cppFastRan = 0;
    g_cppSlowRan = 0;
    ret = LOS_CppSystemInit((UINTPTR)&array[0], (UINTPTR)&array[2], BEFORE_SCATTER);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(g_cppFastRan, 1, g_cppFastRan);
    ICUNIT_ASSERT_EQUAL(g_cppSlowRan, 0, g_cppSlowRan);

    /* AFTER_SCATTER: only slow entry runs */
    g_cppFastRan = 0;
    g_cppSlowRan = 0;
    ret = LOS_CppSystemInit((UINTPTR)&array[0], (UINTPTR)&array[2], AFTER_SCATTER);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(g_cppFastRan, 0, g_cppFastRan);
    ICUNIT_ASSERT_EQUAL(g_cppSlowRan, 1, g_cppSlowRan);

    /* NO_SCATTER */
    g_cppFastRan = 0;
    g_cppSlowRan = 0;
    ret = LOS_CppSystemInit((UINTPTR)&array[0], (UINTPTR)&array[2], NO_SCATTER);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(g_cppFastRan, 1, g_cppFastRan);
    ICUNIT_ASSERT_EQUAL(g_cppSlowRan, 1, g_cppSlowRan);

    return LOS_OK;
}

VOID ItLosCppsupport003(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosCppsupport003", TestCase, TEST_LOS, TEST_FN_KERNELEXT_CPPSUPPORT,
                  TEST_LEVEL0, TEST_FUNCTION);
}
#endif
