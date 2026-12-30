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

#include "It_los_rwsem.h"
#include "los_swtmr.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */


static UINT32 g_rwsemCbDone017 = 0;
static UINT32 g_rwsemH017 = 0;

static VOID SwtmrFunc017(UINT32 param)
{
    UINT32 ret;
    (VOID)param;
    ret = LOS_RwsemPendRead(g_rwsemH017, LOS_NO_WAIT);
    if (ret == LOS_OK) {
        (VOID)LOS_RwsemPostRead(g_rwsemH017);
    }
    g_rwsemCbDone017 = 1;
}

/* Summary: RwsemCreate/RwsemPendRead/RwsemPostRead/RwsemPendWrite(&g_rwsemH017); expects OK, g_rwsemCbDone017=1. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 swtmrId;

    ret = LOS_RwsemCreate(&g_rwsemH017);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_RwsemPendRead(g_rwsemH017, LOS_NO_WAIT);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_RwsemPendRead(g_rwsemH017, LOS_NO_WAIT);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_RwsemPostRead(g_rwsemH017);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_RwsemPostRead(g_rwsemH017);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_RwsemPendWrite(g_rwsemH017, LOS_NO_WAIT);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_RwsemPostWrite(g_rwsemH017);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    g_rwsemCbDone017 = 0;
    ret = LOS_SWTMR_CREATE(10, LOS_SWTMR_MODE_ONCE | LOS_SWTMR_ALIGN_FLAG, (SWTMR_PROC_FUNC)SwtmrFunc017, &swtmrId, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    UINT32 loop = 0;
    while ((g_rwsemCbDone017 == 0) && (loop < 1000)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_ASSERT_EQUAL(g_rwsemCbDone017, 1, g_rwsemCbDone017);

    ret = LOS_RwsemDelete(g_rwsemH017);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_RWSEM
 * @par TestCase_Number
 * ItLosRwsem017
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_RwsemPendRead/LOS_RwsemPendWrite fast paths and system-task warn branch
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: uncontended PendRead twice + PostRead twice.
 * step2: uncontended PendWrite + PostWrite.
 * step3: PendRead inside swtmr callback (system task context).
 * @par TestCase_Expected_Result
 * 1.Fast paths return LOS_OK; system-task warning branch exercised without rejection.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosRwsem017(VOID)
{
    TEST_ADD_CASE("ItLosRwsem017", TestCase, TEST_LOS, TEST_FN_KERNEL_RWSEM, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
