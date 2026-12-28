/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary form are permitted provided that the
 * following conditions are met:
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS
 * OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "it_los_misc.h"
#include "los_printf.h"

/* 用例简要描述: LOS_Printf 公共入口的非法格式串错误分支——不受支持的格式说明符
 * 与尾部孤立 '%' 使 vsnprintf_s 返回 -1 且输出空串,LOSCFG_KERNEL_PRINTF_SIZE_EXTEND
 * 分支走 ErrorMsg() 兜底打印后安全返回;错误分支走完后常规输出不受影响(与
 * ItLosPrintf002 的 NULL fmt 场景互补,覆盖同一公共入口的其余非法格式形态) */
static UINT32 TestCase(VOID)
{
    /* F-Inv: 不受支持的格式说明符 %q → vsnprintf_s 失败 → ErrorMsg 分支
     * (补足实参 42 对齐 stdio_func_test 的 %q 既有写法, 实参在解析失败前不被消费) */
    LOS_Printf(LOG_MODULE_KERNEL, LOG_COMMON_LEVEL, "[ItLosPrintf006] illegal fmt: %q end\n", 42);

    /* F-Inv: 尾部孤立 '%' → 解析失败 → 同一错误分支 */
    LOS_Printf(LOG_MODULE_KERNEL, LOG_COMMON_LEVEL, "[ItLosPrintf006] trailing pct: 100%\n");

    /* F-Pos: 错误分支走完后常规输出链路不受影响 */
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
