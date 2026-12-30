/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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

#include "It_los_mem.h"
#include "los_memory_pri.h" /* OsMemMulPool* list primitives (foreign pool quarantine helper) */

void *g_memPool = NULL;
void *g_testPool = NULL;

UINT8 g_memTcPoolA[TEST_POOL_SIZE] __attribute__((aligned(64)));
UINT8 g_memTcPoolB[TEST_POOL_SIZE] __attribute__((aligned(64)));

/* Reclaim the suite pools before returning them to the system heap: LOS_MemDeInit first removes their
 * multipool registration, otherwise the kernel multipool list keeps dangling pointers. Some cases pair
 * MemStart/MemEnd at case level and overwrite the suite-level pool pointers with NULL, so the suite-level
 * MemEnd would free NULL and leak both pools on every run. */
static void MemPoolReclaim(void)
{
    if (g_memPool != NULL) {
#ifdef LOSCFG_MEM_MUL_POOL
        (VOID)LOS_MemDeInit(g_memPool);
#endif
        (VOID)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, g_memPool);
        g_memPool = NULL;
    }
    if (g_testPool != NULL) {
#ifdef LOSCFG_MEM_MUL_POOL
        (VOID)LOS_MemDeInit(g_testPool);
#endif
        (VOID)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, g_testPool);
        g_testPool = NULL;
    }
}

void MemStart(void)
{
    MemPoolReclaim(); /* reclaim first: a failed path may have skipped MemEnd, or a case overwrote the suite pools */
    g_memPool = LOS_MemAlloc(LOSCFG_SYS_HEAP_ADDR, TEST_MEM_SIZE);
    g_testPool = LOS_MemAlloc(LOSCFG_SYS_HEAP_ADDR, TEST_POOL_SIZE);

    if ((g_memPool == NULL) || (g_testPool == NULL)) {
        PRINT_ERR("alloc failed , mem TestCase would be failed!!!!%p !!! %p", g_memPool, g_testPool);
    }
}

void MemEnd(void)
{
    MemPoolReclaim();
}

void MemInit(void)
{
    (void)LOS_MemInit(g_memPool, TEST_MEM_SIZE);
}

void MemFree(void)
{
#ifdef LOSCFG_MEM_MUL_POOL
    (void)LOS_MemDeInit(g_memPool);
#endif
}

UINT32 MemGetFreeSize(void *pool)
{
    return LOS_MemPoolSizeGet(pool) - LOS_MemTotalUsedGet(pool);
}

UINT32 CalPow(UINT32 exp)
{
    UINT32 pw = 1;
    pw <<= exp;
    return pw;
}

#ifdef LOSCFG_MEM_MUL_POOL_ALLOC
/* The multipool test buffer is allocated on demand (32-byte aligned, like the former static array): a
 * permanent 32 KB static pool eats the SRAM budget, and under coverage instrumentation the gcov counters
 * leave too little heap for 8 KB pthread stacks. The kernel callbacks own its lifetime: OsMulPoolExpand
 * obtains it through allocMemPoolFunc (returning 0 falls back) and freeMemPoolFunc returns it once the
 * pool is de-initialized. Release in any order matches the slot by pointer. */
VOID *g_poolMem[TEST_POOL_MAX_NUM] = {NULL};
UINT32 g_poolNum;

VOID TestGetAddrSize(UINTPTR *poolAddr, UINT32 *poolSize)
{
    UINT32 i;

    for (i = 0; i < TEST_POOL_MAX_NUM; i++) {
        if (g_poolMem[i] == NULL) {
            g_poolMem[i] = LOS_MemAllocAlign(LOSCFG_SYS_HEAP_ADDR, TEST_EACH_POOL_SIZE, 32);
            if (g_poolMem[i] == NULL) {
                break; /* allocation failed: return 0 so the kernel falls back */
            }
            *poolAddr = (UINTPTR)g_poolMem[i];
            *poolSize = TEST_EACH_POOL_SIZE;
            g_poolNum++;
            return;
        }
    }
    *poolAddr = 0;
    *poolSize = 0;
}

VOID TestReleaseAddrSize(VOID *pool)
{
    UINT32 i;

    for (i = 0; i < TEST_POOL_MAX_NUM; i++) {
        if (g_poolMem[i] == pool) {
            (VOID)LOS_MemFree(LOSCFG_SYS_HEAP_ADDR, pool);
            g_poolMem[i] = NULL;
            break;
        }
    }
    if (g_poolNum > 0) {
        g_poolNum--;
    }
}

VOID TEST_MulPoolUnRegister(VOID)
{
    extern UINT32 g_poolFlag;
    extern UINT32 g_mulPoolMux;
    UINT32 i;

    /* Compensate for OsMulPoolShrink silently skipping slab pools: an expanded pool created by LOS_MemInit
     * (bestfit hard-codes the slab attribute, so the slab class becomes a permanently used node) never
     * passes OsCheckPoolNoUsed, so shrink cannot remove it and the hook buffer is never returned. DeInit
     * the slot and return the buffer explicitly here so that every case ends with a clean list. */
    for (i = 0; i < TEST_POOL_MAX_NUM; i++) {
        if (g_poolMem[i] != NULL) {
            if (LOS_MemDeInit(g_poolMem[i]) == LOS_OK) {
                TestReleaseAddrSize(g_poolMem[i]);
            }
        }
    }

    (VOID)LOS_MuxDelete(g_mulPoolMux);
    g_poolFlag = 0;
    g_mulPoolMux = 0;
}

/* Quarantine foreign pools on the multipool list (test side only).
 *
 * LOS_MulPoolAlloc walks the LOS_MemInit pool list before expanding through the registered hooks. In a
 * repeated run the yaffs test pool of the FS domain stays on that list, so every allocation of the
 * multipool cases would be served from it: the hooks never fire, the assertions that an allocation
 * lands in this suite's expanded pool fail, and allocations left behind by early returns leak. The
 * helper removes every pool that is neither the main pool nor one of this suite's slots (g_poolMem[])
 * with OsMemMulPoolDeinit and puts it back with OsMemMulPoolInit when the case ends. Both are plain
 * list operations exported by los_multipool.c. LOS_MemAlloc on a given pool does not walk the list, so
 * the quarantined yaffs volume is unaffected. The emulator board has no yaffs pool, so this is a no-op. */

/* A pool recorded in a g_poolMem slot belongs to this suite (or to an earlier run) and is left alone
 * here; MulPoolUnRegisterIfRegistered at case entry cleans it up through the regular path. */
static BOOL MulPoolIsForeignPool(const VOID *pool)
{
    UINT32 i;

    for (i = 0; i < TEST_POOL_MAX_NUM; i++) {
        if (g_poolMem[i] == pool) {
            return FALSE;
        }
    }
    return TRUE;
}

/* Remove foreign pools from the list and stash up to max of them; returns the count. The main pool stays.
 * Uses OsMemMulPoolDeinit (a plain unlink, unlike LOS_MemDeInit with its LMS and integrity checks); if
 * the stash is full the pool is put back unchanged. */
UINT32 MulPoolForeignPoolsQuarantine(VOID **saved, UINT32 max)
{
    VOID *pool;
    VOID *next;
    UINT32 cnt = 0;

    pool = OsMemMulPoolHeadGet();
    if (pool == NULL) {
        return 0;
    }

    next = ((LosMemPoolInfo *)pool)->nextPool;
    while (next != NULL) {
        pool = next;
        next = ((LosMemPoolInfo *)pool)->nextPool;
        if (!MulPoolIsForeignPool(pool)) {
            continue;
        }
        if (OsMemMulPoolDeinit(pool) == LOS_OK) {
            if (cnt < max) {
                saved[cnt] = pool;
                cnt++;
            } else {
                (VOID)OsMemMulPoolInit(pool, LOS_MemPoolSizeGet(pool));
            }
        }
    }
    return cnt;
}

/* Put the stashed pools back with OsMemMulPoolInit (a plain link; pool content is untouched). */
VOID MulPoolForeignPoolsRestore(VOID **saved, UINT32 cnt)
{
    UINT32 i;

    for (i = 0; i < cnt; i++) {
        (VOID)OsMemMulPoolInit(saved[i], LOS_MemPoolSizeGet(saved[i]));
    }
}
#endif

#ifdef LOSCFG_TEST_SUITE_BASELINE
VOID ItSuiteLosMem(void)
{
    MemStart();

    ItLosMem001();
    ItLosMem002();
    ItLosMem003();
#ifdef LOSCFG_KERNEL_MEM_TLSF
    ItLosMem004();
#endif
    ItLosMem006();
    ItLosMem007();
    ItLosMem008();
    ItLosMem009();
    ItLosMem010();
    ItLosMem011();
#ifndef LOSCFG_MEM_DEBUG
    ItLosMem012();
    ItLosMem013();
#endif
#if !defined(LOSCFG_MEM_HEAD_BACKUP) && !defined(LOSCFG_MEM_TASK_STAT)
    /* When LOSCFG_MEM_HEAD_BACKUP is enabled, the TEST_MEM_SIZE is not enough. */
    ItLosMem014();
#endif
    ItLosMem015();
    ItLosMem016();
    ItLosMem017();
#ifndef LOSCFG_KERNEL_MEM_BESTFIT_LITTLE
    /*
     * bestfit_little's LOS_MemRealloc always moves (alloc+copy+free), it does
     * not support in-place shrink, so these in-place-realloc cases are skipped.
     */
    ItLosMem018();
    ItLosMem019();
    ItLosMem020();
#endif
#if (LOSCFG_TEST_MUCH_LOG == 1) // when enabled, too many logs are printed
    ItLosMem035();
    ItLosMem036();
    ItLosMem037();
    ItLosMem038();
#endif
#ifdef LOSCFG_KERNEL_MEM_TLSF
    ItLosMem040();
#endif
    ItLosMem045();
#if (LOSCFG_MEM_MUL_REGIONS == 1)
    ItLosMem046();
    ItLosMem047();
#endif


#if (LOS_KERNEL_TEST_FULL == 1)
    ItLosTick001(); /* 30-tick delay contract, tolerant of n-1 quantization */
#endif
    /* OsSlabStatisticsGet has no callers, so slab-internal leaks cannot be observed; registered
     * on slab boards only. */
    MemEnd();
}
#endif
