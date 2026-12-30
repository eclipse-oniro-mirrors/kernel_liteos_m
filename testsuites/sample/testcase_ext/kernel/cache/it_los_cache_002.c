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
 * TestCase: DCache enable accepts every valid CacheSize and rejects
 * CACHE_64KB, mirroring the ICache enable contract.
 */

#include "it_los_cache.h"

/* Summary: Cache; expects OK/LOS_NOK. */
static UINT32 TestCase(VOID)
{
    /* Disable DCache before changing size to avoid stale lines. Sequence:
     * disable DCache -> flush DCache -> change DCache size -> enable DCache.
     * After each enable, flush DCache to clear stale lines. Restore 4KB. */
    ArchDCacheFlush();
    ArchDCacheDisable();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_4KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();
    ArchDCacheDisable();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_8KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();
    ArchDCacheDisable();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_16KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();
    ArchDCacheDisable();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_32KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();
    ArchDCacheDisable();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_4KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();
    ArchDCacheDisable();
    ArchDCacheFlush();
#ifdef LOSCFG_ARCH_LINX_M
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_64KB), LOS_OK, LOS_OK);
#else
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_64KB), LOS_NOK, LOS_NOK);
#endif
    ArchDCacheFlush();
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_ARCH
 * @par TestCase_Number
 * ItLosCache002
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface ArchDCacheEnable size validation
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: call ArchDCacheEnable with each CacheSize enum value.
 * step2: verify the four valid sizes return LOS_OK and CACHE_64KB fails.
 * @par TestCase_Expected_Result
 * 1.ArchDCacheEnable returns LOS_OK for CACHE_4KB..CACHE_32KB and fails for
 *   CACHE_64KB.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosCache002(VOID)
{
    TEST_ADD_CASE("ItLosCache002", TestCase, TEST_LOS, TEST_FN_KERNEL_ARCH, TEST_LEVEL0, TEST_FUNCTION);
}
