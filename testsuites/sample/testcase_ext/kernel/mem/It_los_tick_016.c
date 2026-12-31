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

#include "It_los_mem.h"
#include "los_tick.h"
#include "los_tick_pri.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */


/* Summary: CyclePerTickGet/OsCpuTick2MS/OsCpuTick2US; expects OK/SYS_PTR_NULL, cyclePerTick!=0. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 hi = 0;
    UINT32 lo = 0;
    UINT32 cyclePerTick;
    UINT64 expectMs;
    UINT64 expectUs;
    UINT64 actualMs;
    UINT64 actualUs;
    CpuTick cpuTick;

    cyclePerTick = LOS_CyclePerTickGet();
    ICUNIT_ASSERT_NOT_EQUAL(cyclePerTick, 0, cyclePerTick);

    cpuTick.cntHi = 0;
    cpuTick.cntLo = cyclePerTick;
    ret = OsCpuTick2MS(NULL, &hi, &lo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_PTR_NULL, ret);
    ret = OsCpuTick2MS(&cpuTick, NULL, &lo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_PTR_NULL, ret);
    ret = OsCpuTick2MS(&cpuTick, &hi, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_PTR_NULL, ret);

    ret = OsCpuTick2US(NULL, &hi, &lo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_PTR_NULL, ret);
    ret = OsCpuTick2US(&cpuTick, NULL, &lo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_PTR_NULL, ret);
    ret = OsCpuTick2US(&cpuTick, &hi, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SYS_PTR_NULL, ret);

    cpuTick.cntHi = 0;
    cpuTick.cntLo = 10 * cyclePerTick; /* 10 ticks */
    hi = 0;
    lo = 0;
    ret = OsCpuTick2MS(&cpuTick, &hi, &lo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(hi, 0, hi);
    expectMs = ((UINT64)10 * OS_SYS_MS_PER_SECOND) / LOSCFG_BASE_CORE_TICK_PER_SECOND;
    actualMs = lo;
    ICUNIT_ASSERT_WITHIN_EQUAL(actualMs, expectMs - 1, expectMs + 1, actualMs);

    hi = 0;
    lo = 0;
    ret = OsCpuTick2US(&cpuTick, &hi, &lo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(hi, 0, hi);
    expectUs = expectMs * 1000; /* us per ms */
    actualUs = lo;
    ICUNIT_ASSERT_WITHIN_EQUAL(actualUs, expectUs - 1500, expectUs + 1500, actualUs);

    cpuTick.cntHi = 0x40000000;
    cpuTick.cntLo = 0;
    hi = 0;
    lo = 0;
    ret = OsCpuTick2MS(&cpuTick, &hi, &lo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_NOT_EQUAL(hi, 0, hi);

    hi = 0;
    lo = 0;
    ret = OsCpuTick2US(&cpuTick, &hi, &lo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_NOT_EQUAL(hi, 0, hi);

    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_TIME
 * @par TestCase_Number
 * ItLosTick016
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface OsCpuTick2MS/OsCpuTick2US
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: call with NULL in each parameter position (both APIs).
 * step2: convert 10-tick cycles and check ms/us results within tolerance.
 * step3: convert 2^33 cycles and check 64-bit output carry.
 * @par TestCase_Expected_Result
 * 1.NULL parameters rejected with LOS_ERRNO_SYS_PTR_NULL.
 * 2.Conversion results match tick-based expectations.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosTick016(VOID)
{
    TEST_ADD_CASE("ItLosTick016", TestCase, TEST_LOS, TEST_FN_KERNEL_TIME, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
