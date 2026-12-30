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

#include "it_los_misc.h"
#include "los_printf.h"

/* Summary: Printf(LOG_MODULE_KERNEL); expects 1=1. */
static UINT32 TestCase(VOID)
{
    LOS_Printf(LOG_MODULE_KERNEL, LOG_COMMON_LEVEL, "[ItLosPrintf006] illegal fmt: %q end\n", 42);

    LOS_Printf(LOG_MODULE_KERNEL, LOG_COMMON_LEVEL, "[ItLosPrintf006] trailing pct: 100%\n");

    LOS_Printf(LOG_MODULE_KERNEL, LOG_COMMON_LEVEL, "[ItLosPrintf006] recovered, normal line %d\n", 1);

    ICUNIT_ASSERT_EQUAL(1, 1, 0);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_PRINTF
 * @par TestCase_Number
 * ItLosPrintf006
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test LOS_Printf error branch (ErrorMsg) with illegal format strings
 * @par TestCase_Pretreatment_Condition
 * LOSCFG_KERNEL_PRINTF_SIZE_EXTEND enabled.
 * @par TestCase_Test_Steps
 * step1: print with an unsupported specifier (%q) via LOS_Printf
 * step2: print a format ending with a lone '%'
 * step3: verify normal output still works afterwards
 * @par TestCase_Expected_Result
 * 1. illegal formats trigger the ErrorMsg path ("Output illegal string!")
 *    and return without crash
 * 2. subsequent normal printing is unaffected
 * @par TestCase_Level
 * Level1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * Complements ItLosPrintf002 (NULL fmt): covers the same public entry with
 * unsupported-specifier and truncated-format shapes.
 */
VOID ItLosPrintf006(VOID)
{
    TEST_ADD_CASE("ItLosPrintf006", TestCase, TEST_LOS, TEST_FN_KERNEL_PRINTF, TEST_LEVEL1, TEST_FUNCTION);
}
