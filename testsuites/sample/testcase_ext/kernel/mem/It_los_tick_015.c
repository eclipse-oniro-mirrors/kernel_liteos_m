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
#include "los_sched.h"
#include "los_swtmr.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */


static VOID SwtmrFuncTC015(UINT32 param)
{
    (VOID)param;
    return;
}

static VOID TaskF015(VOID)
{
    g_testCount++;
    (VOID)LOS_TaskDelay(20);
    g_testCount++;
}

/* @brief Tests TestCase. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 sleepTicks;
    UINT32 swtmrId;
    UINT32 auxTid;
    UINT32 loop;
    TSK_INIT_PARAM_S taskParam;

    for (loop = 0; loop < 5; loop++) {
        sleepTicks = LOS_SleepTicksGet();
        if (sleepTicks != 0) {
            break;
        }
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_ASSERT_NOT_EQUAL(sleepTicks, 0, sleepTicks);

    ret = LOS_SWTMR_CREATE(100, LOS_SWTMR_MODE_PERIOD | LOS_SWTMR_ALIGN_FLAG, (SWTMR_PROC_FUNC)SwtmrFuncTC015, &swtmrId, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    sleepTicks = LOS_SleepTicksGet();
    ICUNIT_ASSERT_WITHIN_EQUAL(sleepTicks, 0, 100, sleepTicks);

    g_testCount = 0;
    (VOID)memset_s(&taskParam, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskF015;
    taskParam.usTaskPrio = 10;
    taskParam.pcName = "TaskTC015";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
#ifdef LOSCFG_KERNEL_SMP
    taskParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
    ret = LOS_TaskCreate(&auxTid, &taskParam);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    loop = 0;
    while ((g_testCount < 1) && (loop < 100)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_ASSERT_EQUAL(g_testCount, 1, g_testCount);

    sleepTicks = LOS_SleepTicksGet();
    ICUNIT_ASSERT_WITHIN_EQUAL(sleepTicks, 0, 21, sleepTicks);

    loop = 0;
    while ((g_testCount < 2) && (loop < 100)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_ASSERT_EQUAL(g_testCount, 2, g_testCount);

    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_SWTMR_CREATE(50, LOS_SWTMR_MODE_ONCE | LOS_SWTMR_ALIGN_FLAG, (SWTMR_PROC_FUNC)SwtmrFuncTC015, &swtmrId, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    sleepTicks = LOS_SleepTicksGet();
    ICUNIT_ASSERT_WITHIN_EQUAL(sleepTicks, 0, 50, sleepTicks);

    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    (VOID)LOS_SleepTicksGet();

    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_TASKSCHED
 * @par TestCase_Number
 * ItLosTick015
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_SleepTicksGet
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: sample baseline.
 * step2: start a 100-tick periodic swtmr and sample.
 * step3: high-prio aux task self-delays 20 ticks; sample <= 21; aux wakes and exits naturally.
 * step4: 50-tick one-shot swtmr variant; stop/delete and resample.
 * @par TestCase_Expected_Result
 * 1.Samples reflect the nearest expiry of task/swtmr sortlinks.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosTick015(VOID)
{
    TEST_ADD_CASE("ItLosTick015", TestCase, TEST_LOS, TEST_FN_KERNEL_TIME, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
