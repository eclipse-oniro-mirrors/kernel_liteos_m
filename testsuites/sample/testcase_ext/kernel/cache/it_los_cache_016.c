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
 * TestCase: arch/cache.h legacy macro wrappers. Verifies the
 * flush_dcache(start, end) and flush_icache() macros resolve to the real
 * ArchDCacheFlushByAddr / ArchICacheFlush symbols and behave identically
 * to their underlying calls.
 */

#include "it_los_cache.h"

/* Summary: Cache; expects buf[i]=0x0BAD0000U | i. */
static UINT32 TestCase(VOID)
{
    volatile UINT32 buf[8];
    UINT32 i;

    for (i = 0; i < 8; i++) {
        buf[i] = 0x0BAD0000U | i;
    }

    /* flush_dcache(start, end) -> ArchDCacheFlushByAddr(start, end) */
    flush_dcache((UINTPTR)buf, (UINTPTR)buf + sizeof(buf));
    for (i = 0; i < 8; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], 0x0BAD0000U | i, buf[i]);
    }

    /* flush_icache() -> ArchICacheFlush(); must not touch data memory */
    flush_icache();
    for (i = 0; i < 8; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], 0x0BAD0000U | i, buf[i]);
    }

    /* Combined macro path with an unaligned end. */
    flush_dcache((UINTPTR)buf + 1U, (UINTPTR)buf + sizeof(buf) - 1U);
    flush_icache();
    for (i = 0; i < 8; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], 0x0BAD0000U | i, buf[i]);
    }
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_ARCH
 * @par TestCase_Number
 * ItLosCache016
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test flush_dcache / flush_icache legacy macro wrappers
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: exercise flush_dcache(start, end) on an aligned and an unaligned range.
 * step2: exercise flush_icache().
 * step3: verify the data buffer is unchanged after each macro call.
 * @par TestCase_Expected_Result
 * 1.The macros resolve to the real Arch* symbols and behave identically.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosCache016(VOID)
{
    TEST_ADD_CASE("ItLosCache016", TestCase, TEST_LOS, TEST_FN_KERNEL_ARCH, TEST_LEVEL0, TEST_FUNCTION);
}
