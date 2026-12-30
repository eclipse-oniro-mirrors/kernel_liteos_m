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

#include "osTest.h"
#include "It_los_mem.h"


#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_MEM_MUL_MODULE)



/* Summary: MemPoolInit/MemMusedGet/MemMalloc(attr=0) so slab is); expects OK/1/OS_NULL_INT/..., p!=NULL. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 size;
    UINT32 usedBefore;
    UINT32 usedAfter;
    void *p = NULL;
    void *p1 = NULL;
    void *p2 = NULL;
    void *pa = NULL;
    void *newPtr = NULL;
    UINT32 modA = 0;          /* module ID 0 */
    UINT32 modB = 1;          /* module ID 1 */
    UINT32 usedModABase;      /* module A baseline (global counter may be non-zero) */
    UINT32 usedModBBase;      /* module B baseline (global counter may be non-zero) */

    /* Clear the pool buffer before init: g_memTcPoolA is a static array that
     * persists across test runs; LOS_MemPoolInit rebuilds pool headers but does
     * not zero the data area. memset_s here gives a clean pool baseline. */
    (VOID)memset_s(g_memTcPoolA, TEST_MEM_SIZE, 0, TEST_MEM_SIZE);

    /* Use LOS_MemPoolInit(attr=0) so slab is NOT enabled, avoiding slab
     * intercepting the small (0x40/0x80) module allocs that MEM_MUL_MODULE must track. */
    ret = LOS_MemPoolInit(g_memTcPoolA, TEST_MEM_SIZE, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* Record module baselines: LOS_MemMusedGet is a global counter shared across
     * pools (not reset by LOS_MemPoolInit), so prior cases may have left non-zero
     * usage. Subsequent assertions compare deltas against these baselines. */
    usedModABase = LOS_MemMusedGet(modA);
    usedModBBase = LOS_MemMusedGet(modB);

    {
        extern UINT32 g_moduleMemUsedSize[MEM_MODULE_MAX + 1];
        g_moduleMemUsedSize[modA] = 0;
        g_moduleMemUsedSize[modB] = 0;
    }
    usedModABase = 0;
    usedModBBase = 0;

    /* --- LOS_MemMalloc + LOS_MemMusedGet --- */
    usedBefore = LOS_MemMusedGet(modA);

    size = 0x100;
    p = LOS_MemMalloc(g_memTcPoolA, size, modA);
    ICUNIT_GOTO_NOT_EQUAL(p, NULL, 0, EXIT);

    usedAfter = LOS_MemMusedGet(modA);
    ICUNIT_GOTO_EQUAL((usedAfter > usedBefore), 1, 0, EXIT);

    ICUNIT_GOTO_EQUAL((LOS_MemMusedGet(modB) <= usedModBBase), 1, 0, EXIT);

    /* --- LOS_MemMallocAlign --- */
    pa = LOS_MemMallocAlign(g_memTcPoolA, 0x40, 32, modB);
    ICUNIT_GOTO_NOT_EQUAL(pa, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(IS_ALIGNED_SIZE((UINT32)(UINTPTR)pa, 32), 1, 0, EXIT);

    /* Module B usage should have increased after the align alloc */
    ICUNIT_GOTO_EQUAL((LOS_MemMusedGet(modB) > usedModBBase), 1, 0, EXIT);

    /* --- LOS_MemMrealloc (grow) --- */
    p1 = LOS_MemMalloc(g_memTcPoolA, 0x80, modA);
    ICUNIT_GOTO_NOT_EQUAL(p1, NULL, 0, EXIT);

    usedBefore = LOS_MemMusedGet(modA);

    newPtr = LOS_MemMrealloc(g_memTcPoolA, p1, 0x200, modA);
    ICUNIT_GOTO_NOT_EQUAL(newPtr, NULL, 0, EXIT);
    p1 = NULL;

    usedAfter = LOS_MemMusedGet(modA);
    ICUNIT_GOTO_EQUAL((usedAfter > usedBefore), 1, 0, EXIT);

    /* --- LOS_MemMrealloc (shrink) --- */
    usedBefore = LOS_MemMusedGet(modA);

    newPtr = LOS_MemMrealloc(g_memTcPoolA, newPtr, 0x40, modA);
    ICUNIT_GOTO_NOT_EQUAL(newPtr, NULL, 0, EXIT);

    usedAfter = LOS_MemMusedGet(modA);
    ICUNIT_GOTO_EQUAL((usedAfter <= usedBefore), 1, 0, EXIT);

    /* --- LOS_MemMfree --- */
    usedBefore = LOS_MemMusedGet(modA);
    ret = LOS_MemMfree(g_memTcPoolA, p, modA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p = NULL;

    usedAfter = LOS_MemMusedGet(modA);
    ICUNIT_GOTO_EQUAL((usedAfter < usedBefore), 1, 0, EXIT);

    /* Free remaining allocations */
    ret = LOS_MemMfree(g_memTcPoolA, newPtr, modA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    newPtr = NULL;
    ret = LOS_MemMfree(g_memTcPoolA, pa, modB);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    pa = NULL;

    ICUNIT_GOTO_EQUAL((LOS_MemMusedGet(modA) <= usedModABase), 1, 0, EXIT);
    ICUNIT_GOTO_EQUAL((LOS_MemMusedGet(modB) <= usedModBBase), 1, 0, EXIT);

    /* --- Boundary: invalid module ID --- */
    p2 = LOS_MemMalloc(g_memTcPoolA, 0x40, MEM_MODULE_MAX + 1);
    ICUNIT_GOTO_EQUAL(p2, NULL, p2, EXIT);

    ret = LOS_MemMusedGet(MEM_MODULE_MAX + 1);
    ICUNIT_GOTO_EQUAL(ret, OS_NULL_INT, ret, EXIT);

    /* --- Boundary: NULL ptr to LOS_MemMfree --- */
    ret = LOS_MemMfree(g_memTcPoolA, NULL, modA);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

    /* --- Boundary: NULL ptr to LOS_MemMrealloc (acts as malloc) --- */
    p2 = LOS_MemMrealloc(g_memTcPoolA, NULL, 0x40, modA);
    ICUNIT_GOTO_NOT_EQUAL(p2, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL((LOS_MemMusedGet(modA) > 0), 1, 0, EXIT);

    ret = LOS_MemMfree(g_memTcPoolA, p2, modA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p2 = NULL;

EXIT:
    if (p != NULL) {
        (VOID)LOS_MemMfree(g_memTcPoolA, p, modA);
    }
    if (p1 != NULL) {
        (VOID)LOS_MemMfree(g_memTcPoolA, p1, modA);
    }
    if (pa != NULL) {
        (VOID)LOS_MemMfree(g_memTcPoolA, pa, modB);
    }
    if (newPtr != NULL) {
        (VOID)LOS_MemMfree(g_memTcPoolA, newPtr, modA);
    }
    if (p2 != NULL) {
        (VOID)LOS_MemMfree(g_memTcPoolA, p2, modA);
    }
    LOS_MemDeInit(g_memTcPoolA);
    return LOS_OK;
}

#endif /* LOSCFG_KERNEL_MEM_BESTFIT && defined(LOSCFG_MEM_MUL_MODULE) */

VOID ItLosMem057(void)
{
#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_MEM_MUL_MODULE)
    TEST_ADD_CASE("ItLosMem057", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
