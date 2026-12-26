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
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "It_los_mem.h"

/*
 *用例简要描述: LOS_Tick2MS 结果超出 32 位时饱和返回 UINT32_MAX(不回绕)。
 * TICK_PER_SECOND >= 1000 时结果不会超出 32 位, 该板型不注册。
 */
#if (LOSCFG_BASE_CORE_TICK_PER_SECOND < OS_SYS_MS_PER_SECOND)
static UINT32 TestCase(VOID)
{
    /* 不触发饱和的最大入参 */
    UINT64 maxTicks = ((UINT64)UINT32_MAX * LOSCFG_BASE_CORE_TICK_PER_SECOND) / OS_SYS_MS_PER_SECOND;
    UINT32 ms;

    /* F-Pos: 边界值按公式换算 */
    ms = LOS_Tick2MS((UINT32)maxTicks);
    ICUNIT_ASSERT_EQUAL(ms, (UINT32)(maxTicks * OS_SYS_MS_PER_SECOND / LOSCFG_BASE_CORE_TICK_PER_SECOND), ms);

    /* F-Pos: 边界值 + 1 -> 饱和 */
    ms = LOS_Tick2MS((UINT32)maxTicks + 1);
    ICUNIT_ASSERT_EQUAL(ms, UINT32_MAX, ms);

    /* F-Pos: 最大入参 -> 饱和 */
    ms = LOS_Tick2MS(UINT32_MAX);
    ICUNIT_ASSERT_EQUAL(ms, UINT32_MAX, ms);

    return LOS_OK;
}
#endif

VOID ItLosTick018(VOID)
{
#if (LOSCFG_BASE_CORE_TICK_PER_SECOND < OS_SYS_MS_PER_SECOND)
    TEST_ADD_CASE("ItLosTick018", TestCase, TEST_LOS, TEST_FN_KERNEL_TIME, TEST_LEVEL0, TEST_FUNCTION);
#endif
}
