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
 * TestCase: ArchDCacheFlushByVa / ArchDCacheCleanByVa operate on aligned and
 * unaligned bases, including a zero-size range (must be a no-op, no fault)
 * and a sub-line unaligned range.
 */

#include "it_los_cache.h"

/* Summary: Cache; expects buf[i]=i * 7U + 1U. */
static UINT32 TestCase(VOID)
{
    volatile UINT32 buf[16];
    UINT32 i;

    for (i = 0; i < 16; i++) {
        buf[i] = i * 7U + 1U;
    }
    ArchDCacheFlushByVa((UINTPTR)buf, 0U);
    for (i = 0; i < 16; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], i * 7U + 1U, buf[i]);
    }
    ArchDCacheFlushByVa((UINTPTR)buf, sizeof(buf));
    for (i = 0; i < 16; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], i * 7U + 1U, buf[i]);
    }
    ArchDCacheCleanByVa((UINTPTR)buf, sizeof(buf));
    for (i = 0; i < 16; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], i * 7U + 1U, buf[i]);
    }
    ArchDCacheFlushByVa((UINTPTR)buf + 1U, sizeof(buf) - 2U);
    ArchDCacheCleanByVa((UINTPTR)buf + 5U, 11U);
    for (i = 0; i < 16; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], i * 7U + 1U, buf[i]);
    }
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_ARCH
 * @par TestCase_Number
 * ItLosCache006
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface ArchDCacheFlushByVa / ArchDCacheCleanByVa
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: fill a buffer with a known pattern.
 * step2: flush/clean with size 0 (no-op), full size, then unaligned base and
 *        sub-line sizes.
 * step3: verify the pattern is unchanged after each operation.
 * @par TestCase_Expected_Result
 * 1.None of the by-VA operations fault or corrupt the buffer; data survives.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosCache006(VOID)
{
    TEST_ADD_CASE("ItLosCache006", TestCase, TEST_LOS, TEST_FN_KERNEL_ARCH, TEST_LEVEL0, TEST_FUNCTION);
}
