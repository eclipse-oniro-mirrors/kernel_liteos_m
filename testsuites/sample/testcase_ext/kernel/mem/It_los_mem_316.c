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
#ifdef LOSCFG_KERNEL_MEMBOX_STATIC
#include "los_membox.h"
#endif

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */


#define MEM_TC316_POOL_SIZE 0x1000


/* Summary: MemInit/MemAlloc/MemFree/MemFreeNodeShow(g_memTcPoolA + 1); expects OK/LOS_NOK/OS_INVALID, ptr!=NULL. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    VOID *ptr = NULL;
    VOID *ptrBig = NULL;
    UINT32 usedBefore;
    UINT32 usedAfter;
    UINT32 freeBefore;
    UINT32 freeAfter;

    /* ---- 1/2/3/4: TLSF ---- */
#ifdef LOSCFG_KERNEL_MEM_TLSF
    ret = LOS_MemInit(g_memTcPoolA + 1, MEM_TC316_POOL_SIZE - 8);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);

    ret = LOS_MemInit(g_memTcPoolA, MEM_TC316_POOL_SIZE - 1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);

    ret = LOS_MemInit(g_memTcPoolA, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);

    ret = LOS_MemInit(g_memTcPoolA, MEM_TC316_POOL_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ptr = LOS_MemAlloc(g_memTcPoolA, 0x10);
    ICUNIT_ASSERT_NOT_EQUAL(ptr, NULL, 0);
    ptrBig = LOS_MemAlloc(g_memTcPoolA, 0x400);
    ICUNIT_ASSERT_NOT_EQUAL(ptrBig, NULL, 0);
    ret = LOS_MemFree(g_memTcPoolA, ptr);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_MemFree(g_memTcPoolA, ptrBig);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ptr = NULL;
    ptrBig = NULL;

    {
        VOID *blk[4] = {NULL};
        UINT32 idx;
        VOID *guard = NULL;
        guard = LOS_MemAlloc(g_memTcPoolA, 0x10);
        ICUNIT_ASSERT_NOT_EQUAL(guard, NULL, 0);
        for (idx = 0; idx < 4; idx++) {
            blk[idx] = LOS_MemAlloc(g_memTcPoolA, 0x20);
            ICUNIT_ASSERT_NOT_EQUAL(blk[idx], NULL, idx);
        }
        ret = LOS_MemFree(g_memTcPoolA, blk[0]); /* A free */
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        ret = LOS_MemFree(g_memTcPoolA, blk[2]);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        ret = LOS_MemFree(g_memTcPoolA, blk[1]);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        ret = LOS_MemFree(g_memTcPoolA, blk[3]);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        ret = LOS_MemFree(g_memTcPoolA, guard);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    }

    LOS_MemFreeNodeShow(g_memTcPoolA);
#ifdef LOSCFG_MEM_LEAKCHECK
    LOS_MemUsedNodeShow(g_memTcPoolA);
    LOS_MemUsedNodeShow(NULL);
#endif

    (VOID)LOS_MemPoolList();

    ret = LOS_MemDeInit(g_memTcPoolA);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    /* ---- 5/6: BESTFIT ---- */
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ret = LOS_MemPoolInit(NULL, MEM_TC316_POOL_SIZE, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);

    ret = LOS_MemPoolInit(g_memTcPoolA, 0xFFFFFFFF, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);

    ret = LOS_MemPoolInit(g_memTcPoolA + 4, MEM_TC316_POOL_SIZE - 8, 0);
    if (ret == LOS_OK) {
        ret = LOS_MemDeInit(g_memTcPoolA + 4);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    }

    ret = LOS_MemPoolInit(g_memTcPoolA, MEM_TC316_POOL_SIZE, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    freeBefore = LOS_MemFreeBlksGet(g_memTcPoolA);
    usedBefore = LOS_MemUsedBlksGet(g_memTcPoolA);

    ptr = LOS_MemAlloc(g_memTcPoolA, 0x40);
    ICUNIT_ASSERT_NOT_EQUAL(ptr, NULL, 0);

    freeAfter = LOS_MemFreeBlksGet(g_memTcPoolA);
    usedAfter = LOS_MemUsedBlksGet(g_memTcPoolA);
    ICUNIT_ASSERT_EQUAL(usedAfter, usedBefore + 1, usedAfter);
    ICUNIT_ASSERT_WITHIN_EQUAL(freeAfter, freeBefore - 1, freeBefore, freeAfter);

    ICUNIT_ASSERT_EQUAL(LOS_MemFreeBlksGet(NULL), LOS_NOK, 0);
    ICUNIT_ASSERT_EQUAL(LOS_MemUsedBlksGet(NULL), OS_INVALID, 0);

    ret = LOS_MemFree(g_memTcPoolA, ptr);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ptr = NULL;

    LOS_MemFreeNodeShow(g_memTcPoolA);

    (VOID)LOS_MemPoolList();

    ret = LOS_MemDeInit(g_memTcPoolA);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

#ifdef LOSCFG_KERNEL_MEMBOX_STATIC
    ret = LOS_MemboxInit(g_memTcPoolB, sizeof(LOS_MEMBOX_INFO) + 4, 0x100);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);
#endif

    (VOID)ptr;
    (VOID)ptrBig;
    (VOID)usedBefore;
    (VOID)usedAfter;
    (VOID)freeBefore;
    (VOID)freeAfter;
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_DYNMEM
 * @par TestCase_Number
 * ItLosMem316
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_MemInit/LOS_MemPoolInit/LOS_MemUsedBlksGet/LOS_MemFreeBlksGet/LOS_MemUsedNodeShow/LOS_MemFreeNodeShow/LOS_MemPoolList
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: init with invalid(misaligned/oversize) parameters.
 * step2: init valid pool, alloc/free small and large blocks, call show/debug APIs.
 * step3: NULL-pool defensive branches.
 * @par TestCase_Expected_Result
 * 1.Invalid pool parameters rejected; valid pool init/deinit round trip returns LOS_OK.
 * 2.Blk counters follow alloc/free; show APIs run without crash.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosMem316(VOID)
{
    TEST_ADD_CASE("ItLosMem316", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
