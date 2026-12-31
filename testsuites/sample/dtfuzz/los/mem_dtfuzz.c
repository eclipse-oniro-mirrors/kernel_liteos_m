/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "dtfuzz.h"
#include "osTest.h"
#include "los_memory.h"
#include <string.h>

#define FZ_POOL ((VOID *)(UINTPTR)OS_SYS_MEM_ADDR)

static int MemAllocOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    VOID *ptr = LOS_MemAlloc(FZ_POOL, DtfuzzRdU32(data, size, 0) & 0x3FFF);
    if (ptr != NULL) { (VOID)LOS_MemFree(FZ_POOL, ptr); }
    return 0;
}
static const UINT8 kMemAllocSeed[] = { 0x40, 0, 0, 0 };
static const DtfuzzTarget kMemAlloc = {
    "mem_alloc", MemAllocOneInput, kMemAllocSeed, sizeof(kMemAllocSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosMemAlloc, "ItDtfuzzLosMemAlloc", kMemAlloc, TEST_LOS, TEST_FN_KERNEL_DYNMEM)

static int MemAllocAlignOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    VOID *ptr = LOS_MemAllocAlign(FZ_POOL, DtfuzzRdU32(data, size, 0) & 0x1FFF,
                                  (DtfuzzRdU32(data, size, 4) & 1) ? 8 : 4);
    if (ptr != NULL) { (VOID)LOS_MemFree(FZ_POOL, ptr); }
    return 0;
}
static const UINT8 kMemAllocAlignSeed[] = { 0x40, 0, 0, 0, 0x00, 0, 0, 0 };
static const DtfuzzTarget kMemAllocAlign = {
    "mem_allocalign", MemAllocAlignOneInput, kMemAllocAlignSeed, sizeof(kMemAllocAlignSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosMemAllocAlign, "ItDtfuzzLosMemAllocAlign", kMemAllocAlign, TEST_LOS, TEST_FN_KERNEL_DYNMEM)

static int MemReallocOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT8 *ptr = (UINT8 *)LOS_MemAlloc(FZ_POOL, 64);
    if (ptr == NULL) { return 0; }
    (VOID)memset(ptr, 0xAA, 64);
    UINT32 sz = DtfuzzRdU32(data, size, 0) & 0x3FFF;
    UINT8 *np = (UINT8 *)LOS_MemRealloc(FZ_POOL, ptr, sz);
    if (np != NULL) {
        UINT32 keep = (sz < 64) ? sz : 64;
        for (UINT32 i = 0; i < keep; i++) {
            if (np[i] != 0xAA) {
                (VOID)LOS_MemFree(FZ_POOL, np);
                return 4; /* contract violated: realloc corrupted the original content */
            }
        }
        (VOID)LOS_MemFree(FZ_POOL, np);
    } else if (sz > 0) {
        /* realloc failed: the original block is still valid and must be freed here;
           when sz == 0 realloc already freed it, so do not free twice */
        (VOID)LOS_MemFree(FZ_POOL, ptr);
    }
    return 0;
}
static const UINT8 kMemReallocSeed[] = { 0x80, 0, 0, 0 };
static const DtfuzzTarget kMemRealloc = {
    "mem_realloc", MemReallocOneInput, kMemReallocSeed, sizeof(kMemReallocSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosMemRealloc, "ItDtfuzzLosMemRealloc", kMemRealloc, TEST_LOS, TEST_FN_KERNEL_DYNMEM)

static int MemStatsOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) { return 0; }
    (VOID)LOS_MemTotalUsedGet(FZ_POOL);
    (VOID)LOS_MemPoolSizeGet(FZ_POOL);
    LOS_MEM_POOL_STATUS st = {0};
    (VOID)LOS_MemInfoGet(FZ_POOL, &st);
    if ((data[0] & 0x0F) == 0) {
        (VOID)LOS_MemFreeNodeShow(FZ_POOL);
    }
    return 0;
}
static const UINT8 kMemStatsSeed[] = { 0x01 };
static const DtfuzzTarget kMemStats = {
    "mem_stats", MemStatsOneInput, kMemStatsSeed, sizeof(kMemStatsSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosMemStats, "ItDtfuzzLosMemStats", kMemStats, TEST_LOS, TEST_FN_KERNEL_DYNMEM)

VOID ItSuiteDtfuzzLosMem(VOID)
{
    ItDtfuzzLosMemAlloc();
    ItDtfuzzLosMemAllocAlign();
    ItDtfuzzLosMemRealloc();
    ItDtfuzzLosMemStats();
}
