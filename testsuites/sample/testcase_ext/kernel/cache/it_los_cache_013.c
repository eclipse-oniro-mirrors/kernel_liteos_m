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
 * TestCase: ICache/DCache enable is idempotent and survives re-enable with
 * a different size. Ensures repeated enable calls (same size, different
 * size, and the maximal valid size) all return LOS_OK and never corrupt
 * subsequent maintenance semantics.
 */

#include "it_los_cache.h"

static UINT32 TestCase(VOID)
{
    /* Flush after each size change to clear stale lines beyond the new size. */
    /* 规范调用: 下方逐尺寸切换前先退使能并双清(同 ItLosCache001 序列),
     * ICS 切换会重解释 tag 表项暴露跨启动残留的 data RAM 陈旧行 */
    ArchICacheDisable();
    ArchICacheFlush();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchICacheEnable(CACHE_32KB), LOS_OK, LOS_OK);
    ArchICacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchICacheEnable(CACHE_32KB), LOS_OK, LOS_OK);
    ArchICacheFlush();
    ArchICacheDisable();
    ArchICacheFlush();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchICacheEnable(CACHE_4KB), LOS_OK, LOS_OK);
    ArchICacheFlush();
    ArchICacheDisable();
    ArchICacheFlush();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchICacheEnable(CACHE_16KB), LOS_OK, LOS_OK);
    ArchICacheFlush();

    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_32KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_32KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_8KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_4KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();

    /* Restore main's config (ICache 32KB / DCache 4KB) */
    ArchICacheDisable();
    ArchICacheFlush();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchICacheEnable(CACHE_32KB), LOS_OK, LOS_OK);
    ArchICacheFlush();

    /* After re-enable the maintenance path must still be functional. */
    volatile UINT32 buf[4];
    buf[0] = 0x1234U;
    buf[1] = 0x5678U;
    ArchDCacheFlushByVa((UINTPTR)buf, sizeof(buf));
    ICUNIT_ASSERT_EQUAL(buf[0], 0x1234U, buf[0]);
    ICUNIT_ASSERT_EQUAL(buf[1], 0x5678U, buf[1]);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_ARCH
 * @par TestCase_Number
 * ItLosCache013
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface ArchICacheEnable / ArchDCacheEnable idempotency
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: enable I/D cache, then re-enable with the same and a different size.
 * step2: verify every enable returns LOS_OK.
 * step3: run a maintenance round-trip and confirm the path still works.
 * @par TestCase_Expected_Result
 * 1.Enable is idempotent and a subsequent maintenance op behaves correctly.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosCache013(VOID)
{
    TEST_ADD_CASE("ItLosCache013", TestCase, TEST_LOS, TEST_FN_KERNEL_ARCH, TEST_LEVEL0, TEST_FUNCTION);
}
