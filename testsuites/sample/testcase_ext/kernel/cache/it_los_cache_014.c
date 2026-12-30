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
 * TestCase: cache-line boundary precision. Exercises ranges that are
 * exactly one line, exactly two lines, and exact multiples of
 * CACHE_LINE_SIZE so the per-line maintenance loop hits the loop-edge
 * (first/last/only line) paths deterministically. Verifies no fault and
 * data integrity for flush/clean/invalidate at every boundary shape.
 */

#include "it_los_cache.h"

/* Summary: Cache; expects buf[i]=0xB0B00000U | i. */
static UINT32 TestCase(VOID)
{
    /* 8 lines = 256 bytes, comfortably larger than a single line. */
    static volatile UINT32 buf[(CACHE_LINE_SIZE * 8) / sizeof(UINT32)];
    UINT32 n = sizeof(buf) / sizeof(buf[0]);
    UINT32 i;

    for (i = 0; i < n; i++) {
        buf[i] = 0xB0B00000U | i;
    }

    /* Exactly one line at the start. */
    ArchDCacheFlushByVa((UINTPTR)buf, CACHE_LINE_SIZE);
    ArchDCacheCleanByVa((UINTPTR)buf, CACHE_LINE_SIZE);
    ArchDCacheInvByVa((UINTPTR)buf, CACHE_LINE_SIZE);
    for (i = 0; i < n; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], 0xB0B00000U | i, buf[i]);
    }

    /* Exactly two consecutive lines. */
    ArchDCacheFlushByVa((UINTPTR)buf, CACHE_LINE_SIZE * 2);
    ArchDCacheCleanByVa((UINTPTR)buf, CACHE_LINE_SIZE * 2);
    ArchDCacheInvByVa((UINTPTR)buf, CACHE_LINE_SIZE * 2);
    for (i = 0; i < n; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], 0xB0B00000U | i, buf[i]);
    }

    /* Whole buffer: exact multiple of CACHE_LINE_SIZE. */
    ArchDCacheFlushByVa((UINTPTR)buf, sizeof(buf));
    ArchDCacheCleanByVa((UINTPTR)buf, sizeof(buf));
    ArchDCacheInvByVa((UINTPTR)buf, sizeof(buf));
    for (i = 0; i < n; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], 0xB0B00000U | i, buf[i]);
    }

    /* One line mid-buffer (line-aligned interior range). */
    ArchDCacheFlushByVa((UINTPTR)buf + CACHE_LINE_SIZE * 3, CACHE_LINE_SIZE);
    ArchDCacheCleanByVa((UINTPTR)buf + CACHE_LINE_SIZE * 4, CACHE_LINE_SIZE);
    ArchDCacheInvByVa((UINTPTR)buf + CACHE_LINE_SIZE * 5, CACHE_LINE_SIZE);
    for (i = 0; i < n; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], 0xB0B00000U | i, buf[i]);
    }

    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_ARCH
 * @par TestCase_Number
 * ItLosCache014
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test by-VA maintenance at exact cache-line boundaries
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: drive Flush/Clean/InvByVa with exactly one line, two lines, a full
 *        exact-multiple buffer, and an interior single line.
 * step2: verify the buffer is unchanged after each operation.
 * @par TestCase_Expected_Result
 * 1.Each exact-boundary range is handled without fault or data loss.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosCache014(VOID)
{
    TEST_ADD_CASE("ItLosCache014", TestCase, TEST_LOS, TEST_FN_KERNEL_ARCH, TEST_LEVEL0, TEST_FUNCTION);
}
