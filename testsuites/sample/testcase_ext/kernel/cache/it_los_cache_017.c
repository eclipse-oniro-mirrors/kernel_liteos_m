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
 * TestCase: full-sequence regression for the source cache implementation.
 * Loops every public maintenance entry many times to confirm stability
 * and data integrity. Uses static buf (no stack-line sharing with InvByVa)
 * and ArchDCacheFlush (writeback+invalidate, safe for task stack) instead
 * of ArchDCacheInvalidate (pure DCIV, unsafe in task runtime).
 */

#include "it_los_cache.h"

#define CACHE_INTSAFE_LOOPS 500

static UINT32 TestCase(VOID)
{
    static volatile UINT32 buf[32];
    UINT32 i;
    UINT32 loop;

    /* 规范调用: 改尺寸前先退使能并双清, 使能后再清(同 ItLosCache001 序列) */
    ArchICacheDisable();
    ArchICacheFlush();
    ArchDCacheFlush();
    (VOID)ArchICacheEnable(CACHE_32KB);
    ArchICacheFlush();
    (VOID)ArchDCacheEnable(CACHE_4KB);
    ArchDCacheFlush();

    for (loop = 0; loop < CACHE_INTSAFE_LOOPS; loop++) {
        for (i = 0; i < 32; i++) {
            buf[i] = loop * 32U + i;
        }
        /* by-VA family */
        ArchDCacheFlushByVa((UINTPTR)buf, sizeof(buf));
        ArchDCacheCleanByVa((UINTPTR)buf, sizeof(buf));
        ArchDCacheInvByVa((UINTPTR)buf, sizeof(buf));
        ArchICacheFlushByVa((UINTPTR)buf, sizeof(buf));
        /* by-addr family */
        ArchICacheFlushByAddr((UINTPTR)buf, (UINTPTR)buf + sizeof(buf));
        ArchDCacheFlushByAddr((UINTPTR)buf, (UINTPTR)buf + sizeof(buf));
        ArchDCacheCleanByAddr((UINTPTR)buf, (UINTPTR)buf + sizeof(buf));
        ArchDCacheInvByAddr((UINTPTR)buf, (UINTPTR)buf + sizeof(buf));
        /* whole-cache family (ArchDCacheFlush instead of Invalidate: safe for stack) */
        ArchICacheFlush();
        ArchDCacheFlush();
        /* data integrity after the full sequence */
        for (i = 0; i < 32; i++) {
            ICUNIT_ASSERT_EQUAL(buf[i], loop * 32U + i, buf[i]);
        }
    }
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_ARCH
 * @par TestCase_Number
 * ItLosCache017
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interrupt-safety regression of the source cache impl
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: loop CACHE_INTSAFE_LOOPS times.
 * step2: each iteration writes a buffer, then exercises every by-VA, by-addr
 *        and whole-cache maintenance entry, and verifies the buffer.
 * @par TestCase_Expected_Result
 * 1.No hang/fault across all iterations; data integrity preserved.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosCache017(VOID)
{
    TEST_ADD_CASE("ItLosCache017", TestCase, TEST_LOS, TEST_FN_KERNEL_ARCH, TEST_LEVEL0, TEST_FUNCTION);
}
