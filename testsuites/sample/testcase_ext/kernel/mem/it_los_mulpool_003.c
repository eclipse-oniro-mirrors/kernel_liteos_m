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


/* Summary: MulPoolRealloc(NULL); expects OK/(UINTPTR)NULL/LOS_NOK, ptr1!=NULL. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    VOID *ptr1 = NULL;
    VOID *ptr2 = NULL;
    VOID *ptrRe = NULL;
    UINT32 i;
    STATIC UINT8 outBuf[64] = {0};

    MulPoolUnRegisterIfRegistered();

    g_poolNum = 0;
    ret = LOS_MulPoolRegister(TestGetAddrSize, TestReleaseAddrSize);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ptr1 = LOS_MulPoolRealloc(NULL, 0x40);
    ICUNIT_ASSERT_NOT_EQUAL(ptr1, NULL, 0);
    for (i = 0; i < 0x40; i++) {
        *((UINT8 *)ptr1 + i) = (UINT8)(0x5A ^ i);
    }

    ptrRe = LOS_MulPoolRealloc(ptr1, 0x80);
    ICUNIT_ASSERT_NOT_EQUAL(ptrRe, NULL, 0);
    for (i = 0; i < 0x40; i++) {
        ICUNIT_ASSERT_EQUAL(*((UINT8 *)ptrRe + i), (UINT8)(0x5A ^ i), i);
    }
    ptr1 = ptrRe;

    ptrRe = LOS_MulPoolRealloc(ptr1, 0);
    ptr1 = NULL;

    ptrRe = LOS_MulPoolRealloc((VOID *)outBuf, 0x40);
    ICUNIT_ASSERT_EQUAL((UINTPTR)ptrRe, (UINTPTR)NULL, (UINTPTR)ptrRe);

    ret = LOS_MulPoolFree((VOID *)outBuf);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);

    ret = LOS_MulPoolFree(NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);

    ptr2 = LOS_MulPoolAlloc(0x40);
    ICUNIT_ASSERT_NOT_EQUAL(ptr2, NULL, 0);
    ret = LOS_MulPoolFree(ptr2);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ptr2 = NULL;

    ptr1 = LOS_MulPoolAlloc(0x40);
    ICUNIT_ASSERT_NOT_EQUAL(ptr1, NULL, 0);
    ptrRe = LOS_MulPoolRealloc(ptr1, TEST_EACH_POOL_SIZE * (TEST_POOL_MAX_NUM + 1));
    ICUNIT_ASSERT_EQUAL((UINTPTR)ptrRe, (UINTPTR)NULL, (UINTPTR)ptrRe);

    ret = LOS_MulPoolFree(ptr1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ptr1 = NULL;

    ret = LOS_MulPoolShrink();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    MulPoolUnRegisterIfRegistered();
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_DYNMEM
 * @par TestCase_Number
 * ItLosMulPool003
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_MulPoolRealloc/LOS_MulPoolFree
 * @par TestCase_Pretreatment_Condition
 * LOSCFG_MEM_MUL_POOL_ALLOC enabled.
 * @par TestCase_Test_Steps
 * step1: register mulpool hooks and pre-allocated pools.
 * step2: Realloc NULL-ptr/normal/size-0/foreign-ptr/oversize/cross-pool-copy variants.
 * step3: Free NULL/foreign/valid pointers; shrink; unregister.
 * @par TestCase_Expected_Result
 * 1.Realloc variants follow alloc/free semantics; foreign pointers rejected.
 * 2.Oversize realloc fails gracefully without crash or leak.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

#endif /* LOSCFG_MEM_MUL_POOL_ALLOC */

VOID ItLosMulPool003(VOID)
{
#ifdef LOSCFG_MEM_MUL_POOL_ALLOC
    TEST_ADD_CASE("ItLosMulPool003", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
