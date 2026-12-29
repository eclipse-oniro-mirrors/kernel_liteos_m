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
 * TestCase: combined enable + maintenance scenario. Enables I/D cache,
 * exercises prefetch init, runs a write/flush/read round-trip, then invokes
 * every public ByVa/ByAddr/whole-cache entry to confirm the full interface
 * is wired and reachable through the bundled archive.
 */

#include "it_los_cache.h"

static UINT32 TestCase(VOID)
{
    static volatile UINT32 buf[32];
    UINT32 i;

    /* 规范调用(同 ItLosCache001 序列): 改 I-cache 尺寸前先退使能并双清, 使能后
     * 立即再清——ICS 切换会重解释 tag 表项, 暴露跨启动残留的 data RAM 陈旧行 */
    ArchICacheDisable();
    ArchICacheFlush();
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchICacheEnable(CACHE_32KB), LOS_OK, LOS_OK);
    ArchICacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchDCacheEnable(CACHE_4KB), LOS_OK, LOS_OK);
    ArchDCacheFlush();
    ICUNIT_ASSERT_EQUAL(ArchICachePrefetchEnable(CACHE_PREF_4_LINES), LOS_OK, LOS_OK);
    ICUNIT_ASSERT_EQUAL(ArchDCachePrefetchEnable(CACHE_PREF_4_LINES, CACHE_PREF_4_LINES), LOS_OK, LOS_OK);

    for (i = 0; i < 32; i++) {
        buf[i] = (0x30000U | i);
    }
    ArchDCacheFlushByVa((UINTPTR)buf, sizeof(buf));
    ArchDCacheCleanByVa((UINTPTR)buf, sizeof(buf));
    ArchDCacheInvByVa((UINTPTR)buf, sizeof(buf));
    for (i = 0; i < 32; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], (0x30000U | i), buf[i]);
    }

    ArchICacheFlushByVa((UINTPTR)buf, sizeof(buf));
    ArchICacheFlushByAddr((UINTPTR)buf, (UINTPTR)buf + sizeof(buf));
    ArchDCacheFlushByAddr((UINTPTR)buf, (UINTPTR)buf + sizeof(buf));
    ArchDCacheCleanByAddr((UINTPTR)buf, (UINTPTR)buf + sizeof(buf));
    ArchDCacheInvByAddr((UINTPTR)buf, (UINTPTR)buf + sizeof(buf));

    ArchICacheFlush();
    ArchDCacheFlush();

    for (i = 0; i < 32; i++) {
        ICUNIT_ASSERT_EQUAL(buf[i], (0x30000U | i), buf[i]);
    }
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_ARCH
 * @par TestCase_Number
 * ItLosCache011
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface coverage: every public ArchCache entry is reachable
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: enable I/D cache and prefetch for both caches.
 * step2: write a buffer and exercise flush/clean/invalidate by-VA, by-addr and
 *        whole-cache forms in sequence.
 * step3: verify the buffer survives the full maintenance sequence.
 * @par TestCase_Expected_Result
 * 1.Every public cache API returns/completes and data integrity is preserved.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosCache011(VOID)
{
    TEST_ADD_CASE("ItLosCache011", TestCase, TEST_LOS, TEST_FN_KERNEL_ARCH, TEST_LEVEL0, TEST_FUNCTION);
}
