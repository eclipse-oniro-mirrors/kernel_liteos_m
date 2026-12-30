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

#include "It_los_mem.h"
#include "los_slab.h"
#include "los_slab_pri.h"

#ifdef LOSCFG_KERNEL_MEM_SLAB_EXTENTION
#define MEMBOX_TC312_POOL_SIZE  0x2000
#define MEMBOX_TC312_SMALL_SIZE 0x20
#define MEMBOX_TC312_LARGE_SIZE 0x100


/* Summary: LOS_MemPoolInit/Alloc/Free with the SLAB mask attribute on a dedicated pool; expects OK. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 i;
    BOOL poolInit = FALSE;
    VOID *smallBlk = NULL;
    VOID *largeBlk = NULL;
    UINT32 usedBefore = 0;
    UINT32 usedAfter = 0;
    UINT32 cfgLarge[SLAB_MEM_COUNT] = {2 * SLAB_MEM_ALLOCATOR_SIZE, SLAB_MEM_ALLOCATOR_SIZE,
                                       SLAB_MEM_ALLOCATOR_SIZE, SLAB_MEM_ALLOCATOR_SIZE};
    UINT32 cfgDefault[SLAB_MEM_COUNT];

    LOS_SlabSizeCfg(cfgLarge, SLAB_MEM_COUNT);

    ret = LOS_MemPoolInit(g_memTcPoolA, MEMBOX_TC312_POOL_SIZE, LOS_MEM_INIT_ATTR_SLAB_MSK);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    poolInit = TRUE;

    usedBefore = LOS_MemTotalUsedGet(g_memTcPoolA);

    smallBlk = LOS_MemAlloc(g_memTcPoolA, MEMBOX_TC312_SMALL_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(smallBlk, NULL, 0, EXIT);
    (VOID)memset_s(smallBlk, MEMBOX_TC312_SMALL_SIZE, 0x5A, MEMBOX_TC312_SMALL_SIZE);
    ret = LOS_MemFree(g_memTcPoolA, smallBlk);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    smallBlk = NULL;

    for (i = 0; i < 5; i++) {
        smallBlk = LOS_MemAlloc(g_memTcPoolA, MEMBOX_TC312_SMALL_SIZE);
        ICUNIT_GOTO_NOT_EQUAL(smallBlk, NULL, i, EXIT);
        ret = LOS_MemFree(g_memTcPoolA, smallBlk);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        smallBlk = NULL;
    }

    largeBlk = LOS_MemAlloc(g_memTcPoolA, MEMBOX_TC312_LARGE_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(largeBlk, NULL, 0, EXIT);
    (VOID)memset_s(largeBlk, MEMBOX_TC312_LARGE_SIZE, 0xA5, MEMBOX_TC312_LARGE_SIZE);
    ret = LOS_MemFree(g_memTcPoolA, largeBlk);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    largeBlk = NULL;
    usedAfter = LOS_MemTotalUsedGet(g_memTcPoolA);
    ICUNIT_GOTO_EQUAL(usedAfter, usedBefore, usedAfter - usedBefore, EXIT);

EXIT:
    if (smallBlk != NULL) {
        (VOID)LOS_MemFree(g_memTcPoolA, smallBlk);
        smallBlk = NULL;
    }
    if (largeBlk != NULL) {
        (VOID)LOS_MemFree(g_memTcPoolA, largeBlk);
        largeBlk = NULL;
    }
    if (poolInit == TRUE) {
#ifdef LOSCFG_MEM_MUL_POOL
        (VOID)LOS_MemDeInit(g_memTcPoolA);
#endif
    }
    for (i = 0; i < SLAB_MEM_COUNT; i++) {
        cfgDefault[i] = SLAB_MEM_ALLOCATOR_SIZE;
    }
    LOS_SlabSizeCfg(cfgDefault, SLAB_MEM_COUNT);
    return LOS_OK;
}
#endif

VOID ItLosMem312(VOID)
{
#ifdef LOSCFG_KERNEL_MEM_SLAB_EXTENTION
    TEST_ADD_CASE("ItLosMem312", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
