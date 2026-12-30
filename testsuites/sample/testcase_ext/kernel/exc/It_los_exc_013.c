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

#include "it_los_exc.h"
#include "los_debug.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

extern UINT32 LOS_RegExcHook(EXC_TYPE excType, ExcHookFn excHookFn);
extern UINT32 LOS_UnRegExcHook(EXC_TYPE excType, ExcHookFn excHookFn);

#ifdef LOSCFG_PLATFORM_EXC

static UINT32 g_cntA013 = 0;
static UINT32 g_cntB013 = 0;

#define EXC013_REG_LOOP_MAX 65

static VOID Exc013HookA(EXC_TYPE excType)
{
    (VOID)excType;
    g_cntA013++;
}

static VOID Exc013HookB(EXC_TYPE excType)
{
    (VOID)excType;
    g_cntB013++;
}

static VOID Exc013DummyHook(EXC_TYPE excType)
{
    (VOID)excType;
}

/* Summary: RegExcHook/OsDoExcHook/UnRegExcHook(EXC_ASSERT); expects OK/SYS_HOOK_IS_FULL, g_cntA013=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 fillCnt = 0;

    g_cntA013 = 0;
    g_cntB013 = 0;

    ret = LOS_RegExcHook(EXC_ASSERT, Exc013HookA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_RegExcHook(EXC_ASSERT, Exc013HookB);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    OsDoExcHook(EXC_ASSERT);
    ICUNIT_GOTO_EQUAL(g_cntA013, 1, g_cntA013, EXIT);
    ICUNIT_GOTO_EQUAL(g_cntB013, 1, g_cntB013, EXIT);

    ret = LOS_UnRegExcHook(EXC_ASSERT, Exc013HookA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    OsDoExcHook(EXC_ASSERT);
    ICUNIT_GOTO_EQUAL(g_cntA013, 1, g_cntA013, EXIT);
    ICUNIT_GOTO_EQUAL(g_cntB013, 2, g_cntB013, EXIT);

    for (i = 0; i < EXC013_REG_LOOP_MAX; i++) {
        ret = LOS_RegExcHook(EXC_ASSERT, Exc013DummyHook);
        if (ret != LOS_OK) {
            break;
        }
        fillCnt++;
    }
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_SYS_HOOK_IS_FULL, ret, EXIT);

    for (i = 0; i < fillCnt; i++) {
        ret = LOS_UnRegExcHook(EXC_ASSERT, Exc013DummyHook);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    }
    ret = LOS_UnRegExcHook(EXC_ASSERT, Exc013HookB);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_RegExcHook(EXC_ASSERT, Exc013DummyHook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_UnRegExcHook(EXC_ASSERT, Exc013DummyHook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    return LOS_OK;

EXIT:
    for (i = 0; i < fillCnt; i++) {
        (VOID)LOS_UnRegExcHook(EXC_ASSERT, Exc013DummyHook);
    }
    (VOID)LOS_UnRegExcHook(EXC_ASSERT, Exc013HookA);
    (VOID)LOS_UnRegExcHook(EXC_ASSERT, Exc013HookB);
    return LOS_OK;
}
#endif /* LOSCFG_PLATFORM_EXC */

/**
 * @ingroup TEST_FN_KERNELEXT_EXCHOOK
 * @par TestCase_Number
 * ItLosExc013
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test LOS_RegExcHook/LOS_UnRegExcHook full-pool and non-head-node removal
 * @par TestCase_Pretreatment_Condition
 * LOSCFG_PLATFORM_EXC enabled (the board).
 * @par TestCase_Test_Steps
 * step1: register two hooks of the same type, dispatch via OsDoExcHook (reverse order).
 * step2: unregister the first-registered (non-head) hook -> preNode relink
 *        (los_exchook.c:124), dispatch again only the remaining one.
 * step3: loop-register dummy hooks until the node pool is full (startup-registered
 *        OsExcMsgDump counted), assert LOS_ERRNO_SYS_HOOK_IS_FULL (los_exchook.c:100-101).
 * step4: drain all dummies and hooks, verify the pool is reusable again.
 * @par TestCase_Expected_Result
 * 1.non-head unregister leaves only the other hook dispatched.
 * 2.registering beyond the limit returns LOS_ERRNO_SYS_HOOK_IS_FULL.
 * 3.after cleanup, register/unregister works again (LOS_OK).
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */
VOID ItLosExc013(VOID)
{
#ifdef LOSCFG_PLATFORM_EXC
    TEST_ADD_CASE("ItLosExc013", Testcase, TEST_LOS, TEST_FN_KERNELEXT_EXCHOOK, TEST_LEVEL1, TEST_FUNCTION);
#endif
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
