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
 * Description: cppsupport test case 002
 */

#include "osTest.h"
#include "It_los_cppsupport.h"

/* ItLosCppsupport002: parameter validation -
 *  - initArrayEnd < initArrayStart: returns LOS_NOK and executes NOTHING
 *    (the obsolete two-argument form does not check the bounds: nothing runs, LOS_OK);
 *  - empty table (start == end): valid, returns LOS_OK, executes nothing. */

static volatile UINT32 g_cppInvalidRan;

static VOID CppInvalidEntry(VOID)
{
    g_cppInvalidRan++;
}

/* Summary: CppSystemInit((UINTPTR); expects OK/LOS_NOK, g_cppInvalidRan=0. */
static UINT32 TestCase(VOID)
{
    UINTPTR array[2];
    INT32 ret;

    g_cppInvalidRan = 0;
    array[0] = (UINTPTR)CppInvalidEntry;
    array[1] = (UINTPTR)CppInvalidEntry;

    /* end < start: rejected, nothing runs */
#ifdef LOSCFG_OBSOLETE_API
    /* the obsolete form does not check the bounds: nothing runs and LOS_OK is returned */
    ret = LOS_CppSystemInit((UINTPTR)&array[1], (UINTPTR)&array[0]);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#else
    ret = LOS_CppSystemInit((UINTPTR)&array[1], (UINTPTR)&array[0], NO_SCATTER);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);
#endif
    ICUNIT_ASSERT_EQUAL(g_cppInvalidRan, 0, g_cppInvalidRan);

    /* empty table: accepted, nothing runs */
#ifdef LOSCFG_OBSOLETE_API
    ret = LOS_CppSystemInit((UINTPTR)&array[0], (UINTPTR)&array[0]);
#else
    ret = LOS_CppSystemInit((UINTPTR)&array[0], (UINTPTR)&array[0], NO_SCATTER);
#endif
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(g_cppInvalidRan, 0, g_cppInvalidRan);

    return LOS_OK;
}

VOID ItLosCppsupport002(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosCppsupport002", TestCase, TEST_LOS, TEST_FN_KERNELEXT_CPPSUPPORT,
                  TEST_LEVEL0, TEST_FUNCTION);
}
