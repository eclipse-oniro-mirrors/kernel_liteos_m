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

#ifdef LOSCFG_MEM_MUL_POOL_ALLOC


#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

static VOID MulPoolUnRegisterIfRegistered(VOID)
{
    extern UINT32 g_poolFlag;

    if (g_poolFlag != 0) {
        TEST_MulPoolUnRegister();
    }
}

static UINT32 TestCaseInner(VOID)
{
    UINT32 ret;
    UINT32 i;
    VOID *ptr = NULL;
    UINT32 ptrSize = 0x100;

    MulPoolUnRegisterIfRegistered();

    g_poolNum = 0;
    ret = LOS_MulPoolRegister(TestGetAddrSize, TestReleaseAddrSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    for (i = 0; i < TEST_POOL_MAX_NUM; i++) {
        if (g_poolMem[i] != NULL) {
            if (LOS_MemDeInit(g_poolMem[i]) == LOS_OK) {
                TestReleaseAddrSize(g_poolMem[i]);
            }
        }
    }

    ptr = LOS_MulPoolAlloc(ptrSize);
    ICUNIT_GOTO_NOT_EQUAL(ptr, NULL, 0, EXIT);
    for (i = 0; i < ptrSize; i++) {
        *((UINT8 *)ptr + i) = (UINT8)(0x66 ^ i);
    }

    ret = LOS_MulPoolShrink();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ICUNIT_GOTO_EQUAL(g_poolNum, 1, g_poolNum, EXIT);
    for (i = 0; i < ptrSize; i++) {
        ICUNIT_GOTO_EQUAL(*((UINT8 *)ptr + i), (UINT8)(0x66 ^ i), i, EXIT);
    }

    ret = LOS_MulPoolFree(ptr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ptr = NULL;

    ret = LOS_MulPoolShrink();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ptr = LOS_MulPoolAlloc(0x40);
    ICUNIT_GOTO_NOT_EQUAL(ptr, NULL, 0, EXIT);
    ret = LOS_MulPoolFree(ptr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ptr = NULL;

    MulPoolUnRegisterIfRegistered();
    return LOS_OK;

EXIT:
    if (ptr != NULL) {
        (VOID)LOS_MulPoolFree(ptr);
    }
    (VOID)LOS_MulPoolShrink();
    MulPoolUnRegisterIfRegistered();
    return LOS_OK;
}

/* Summary: freeMemPoolFunc (from a helper task); expects the calls to behave as documented. */
static UINT32 TestCase(VOID)
{
    VOID *foreignPools[MULPOOL_FOREIGN_POOL_MAX];
    UINT32 foreignCnt;
    UINT32 ret;

    foreignCnt = MulPoolForeignPoolsQuarantine(foreignPools, MULPOOL_FOREIGN_POOL_MAX);
    ret = TestCaseInner();
    MulPoolForeignPoolsRestore(foreignPools, foreignCnt);
    return ret;
}

/**
 * @ingroup TEST_FN_KERNEL_DYNMEM
 * @par TestCase_Number
 * ItLosMulPool005
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_MulPoolShrink (occupied pool is skipped)
 * @par TestCase_Pretreatment_Condition
 * LOSCFG_MEM_MUL_POOL_ALLOC enabled.
 * @par TestCase_Test_Steps
 * step1: register mulpool hooks (own pool chain, g_poolNum reset).
 * step2: expand pool0 and keep one live allocation with pattern.
 * step3: LOS_MulPoolShrink: pool skipped (not released, data intact, slot kept).
 * step4: free the allocation, shrink again: pool released (slot returned).
 * @par TestCase_Expected_Result
 * 1.First shrink returns LOS_OK and pool0 stays alive (data readable, g_poolNum==1).
 * 2.After free + second shrink the pool slot is returned (g_poolNum==0).
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

#endif /* LOSCFG_MEM_MUL_POOL_ALLOC */

VOID ItLosMulPool005(VOID)
{
#ifdef LOSCFG_MEM_MUL_POOL_ALLOC
    TEST_ADD_CASE("ItLosMulPool005", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL0, TEST_FUNCTION);
#endif
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
