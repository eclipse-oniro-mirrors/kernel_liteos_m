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


#include "it_los_cache.h"
#include "los_printf.h"

#define CACHE78_OLD 0xA5A50000U
#define CACHE78_NEW 0xC0DE600DU

static volatile UINT32 g_cache78ProbeA = CACHE78_OLD;
static volatile UINT32 g_cache78ProbeB = CACHE78_OLD;
static volatile UINT32 g_cache78ProbeC = CACHE78_OLD;
static volatile UINT32 g_cache78ProbeD = CACHE78_OLD;

/* Summary: cache flush, clean and invalidate over a static global variable; expects defects = 0. */
static UINT32 TestCase(VOID)
{
    UINT32 readBack;
    UINT32 defects = 0;

    ArchICacheDisable();
    ArchICacheFlush();
    ArchDCacheFlush();
    (VOID)ArchICacheEnable(CACHE_32KB);
    ArchICacheFlush();
    (VOID)ArchDCacheEnable(CACHE_32KB);

    ArchDCacheFlush();
    g_cache78ProbeA = CACHE78_NEW;
    ArchDCacheInvByVa((UINTPTR)&g_cache78ProbeA, sizeof(g_cache78ProbeA));
    readBack = g_cache78ProbeA;
    dprintf("[cache78]A inv-by-va: read 0x%08x(expect 0x%08x) %s\n",
            readBack, CACHE78_NEW, (readBack == CACHE78_NEW) ? "OK" : "WRITE-LOST");
    if (readBack != CACHE78_NEW) {
        defects++;
    }

    ArchDCacheFlush();
    g_cache78ProbeB = CACHE78_NEW;
    ArchDCacheInvByVa((UINTPTR)&g_cache78ProbeB, sizeof(g_cache78ProbeB));
    readBack = g_cache78ProbeB;
    dprintf("[cache78]B inv-by-va: read 0x%08x(expect 0x%08x) %s\n",
            readBack, CACHE78_NEW, (readBack == CACHE78_NEW) ? "OK" : "WRITE-LOST");
    if (readBack != CACHE78_NEW) {
        defects++;
    }

    ArchDCacheFlush();
    g_cache78ProbeC = CACHE78_NEW;
    ArchDCacheInvByAddr((UINTPTR)&g_cache78ProbeC, (UINTPTR)&g_cache78ProbeC + sizeof(g_cache78ProbeC));
    readBack = g_cache78ProbeC;
    dprintf("[cache78]C inv-by-addr: read 0x%08x(expect 0x%08x) %s\n",
            readBack, CACHE78_NEW, (readBack == CACHE78_NEW) ? "OK" : "WRITE-LOST");
    if (readBack != CACHE78_NEW) {
        defects++;
    }

    ArchDCacheFlush();
    g_cache78ProbeD = CACHE78_NEW;
    ArchDCacheFlush();
    readBack = g_cache78ProbeD;
    dprintf("[cache78]D flush-all: read 0x%08x(expect 0x%08x) %s\n",
            readBack, CACHE78_NEW, (readBack == CACHE78_NEW) ? "OK" : "WRITE-LOST");
    if (readBack != CACHE78_NEW) {
        defects++;
    }

    dprintf("[cache78] total write-lost ops: %u/4\n", defects);

    dprintf("[cache78]F seq-loop: enter (1000 passes)...\n");
    {
        static volatile UINT32 fbuf[32];
        UINT32 it, k;
        for (it = 0; it < 1000U; it++) {
            (VOID)ArchICacheEnable(CACHE_32KB);
            ArchICacheFlush();
            (VOID)ArchDCacheEnable(CACHE_32KB);
            (VOID)ArchICachePrefetchEnable(CACHE_PREF_4_LINES);
            (VOID)ArchDCachePrefetchEnable(CACHE_PREF_4_LINES, CACHE_PREF_4_LINES);
            for (k = 0; k < 32; k++) {
                fbuf[k] = 0x30000U | k;
            }
            ArchDCacheFlushByVa((UINTPTR)fbuf, sizeof(fbuf));
            ArchDCacheCleanByVa((UINTPTR)fbuf, sizeof(fbuf));
            ArchDCacheInvByVa((UINTPTR)fbuf, sizeof(fbuf));
            ArchICacheFlushByVa((UINTPTR)fbuf, sizeof(fbuf));
            ArchICacheFlushByAddr((UINTPTR)fbuf, (UINTPTR)fbuf + sizeof(fbuf));
            ArchDCacheFlushByAddr((UINTPTR)fbuf, (UINTPTR)fbuf + sizeof(fbuf));
            ArchDCacheCleanByAddr((UINTPTR)fbuf, (UINTPTR)fbuf + sizeof(fbuf));
            ArchDCacheInvByAddr((UINTPTR)fbuf, (UINTPTR)fbuf + sizeof(fbuf));
            ArchICacheFlush();
            ArchDCacheFlush();
        }
        dprintf("[cache78]F seq-loop: SURVIVED %u passes\n", it);
    }
    ICUNIT_ASSERT_EQUAL(defects, 0, defects);
    return LOS_OK;
}

VOID ItLosCache012(VOID)
{
    TEST_ADD_CASE("ItLosCache012", TestCase, TEST_LOS, TEST_FN_KERNEL_ARCH, TEST_LEVEL0, TEST_FUNCTION);
}
