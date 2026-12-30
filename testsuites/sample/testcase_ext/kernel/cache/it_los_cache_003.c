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
 * TestCase: ICache prefetch init accepts the full 1..8 line range and
 * rejects the sentinel CACHE_PREF_LINES_MAX.
 */

#include "it_los_cache.h"

/* Summary: Cache; expects OK. */
static UINT32 TestCase(VOID)
{
    ICUNIT_ASSERT_EQUAL(ArchICachePrefetchEnable(CACHE_PREF_1_LINES), LOS_OK, LOS_OK);
    ICUNIT_ASSERT_EQUAL(ArchICachePrefetchEnable(CACHE_PREF_4_LINES), LOS_OK, LOS_OK);
    ICUNIT_ASSERT_EQUAL(ArchICachePrefetchEnable(CACHE_PREF_8_LINES), LOS_OK, LOS_OK);
    ICUNIT_ASSERT_NOT_EQUAL(ArchICachePrefetchEnable(CACHE_PREF_LINES_MAX), LOS_OK, LOS_OK);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_ARCH
 * @par TestCase_Number
 * ItLosCache003
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface ArchICachePrefetchEnable range validation
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: call ArchICachePrefetchEnable with several valid CachePrefLines
 *        values plus the sentinel CACHE_PREF_LINES_MAX.
 * step2: verify valid 1/4/8 lines succeed and the sentinel fails.
 * @par TestCase_Expected_Result
 * 1.ArchICachePrefetchEnable returns LOS_OK for 1..8 lines and fails for
 *   CACHE_PREF_LINES_MAX.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosCache003(VOID)
{
    TEST_ADD_CASE("ItLosCache003", TestCase, TEST_LOS, TEST_FN_KERNEL_ARCH, TEST_LEVEL0, TEST_FUNCTION);
}
