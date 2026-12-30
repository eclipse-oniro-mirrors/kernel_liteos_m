/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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

#include "It_los_sem.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/*
 * Ported from liteos_a testsuites sem It_smp_*.c.
 * Adaptations: LOSCFG_KERNEL_SMP body gate (UP builds compile an empty
 * registration stub); HalIrqSetAffinity -> LOS_HwiSetAffinity (public API,
 * GICv2 ITARGETSR byte write = liteos_a gic_v2.c:63 semantics);
 * TEST_HwiClear/TEST_HwiDelete -> TestHwiClear/TestHwiDelete; atomic
 * counter arg cast; g_usSemID->g_usSemID. Shared helpers live in osTest.c.
 */
#ifdef LOSCFG_KERNEL_SMP

static UINT32 g_ret = 0;
static VOID TaskF01(VOID)
{
    UINT32 ret;
    (VOID)LOS_AtomicInc((Atomic *)&g_testCount);
    ret = LOS_SemPend(g_usSemID, LOS_WAIT_FOREVER);
    ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_OK, ret);

    TestDumpCpuid();
    (VOID)LOS_AtomicInc((Atomic *)&g_testCount);
    return;
}

static VOID TaskF02(VOID)
{
    UINT32 ret, i;
    (VOID)LOS_AtomicInc((Atomic *)&g_testCount);

    for (i = 0; i < TRandom() % 500; i++) { // Gets a random value of 0-500
    }

    ret = LOS_SemDelete(g_usSemID); // delete event in other cpu
    g_ret = ret;

    TestDumpCpuid();
    (VOID)LOS_AtomicInc((Atomic *)&g_testCount);
    return;
}

/* Summary: SemCreate/SemPost/SemDelete(0); expects OK/SEM_INVALID, 1=0, g_testCount 4. */
static UINT32 Testcase(VOID)
{
    UINT32 ret, currCpuid, i, j;
    TSK_INIT_PARAM_S testTask;
    LosTaskCB *cb = NULL;
    (VOID)cb;

    currCpuid = (ArchCurrCpuid() + 1) % (LOSCFG_KERNEL_CORE_NUM);

    for (i = 0; i < LOOP; i++) {
        g_testCount = 0;
        g_ret = 0;
        ret = LOS_SemCreate(0, &g_usSemID);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

        TEST_TASK_PARAM_INIT_AFFI(testTask, "it_event_031_task1", TaskF01, TASK_PRIO_TEST - 1,
            CPUID_TO_AFFI_MASK(ArchCurrCpuid())); // current cpu
        ret = LOS_TaskCreate(&g_testTaskID01, &testTask);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

        TEST_TASK_PARAM_INIT_AFFI(testTask, "it_event_031_task2", TaskF02, TASK_PRIO_TEST - 1,
            CPUID_TO_AFFI_MASK(currCpuid)); // other cpu
        ret = LOS_TaskCreate(&g_testTaskID02, &testTask);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

        do {
            __asm__ volatile("nop");
        } while (g_testCount == 1); // wait for task f02

        for (j = 0; j < TRandom() % 500; j++) { // Gets a random value of 0-500
        }

        ret = LOS_SemPost(g_usSemID); // post sem  in other cpu
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

        TEST_BUSY_DELAY(g_testCount, 4, 100); // 100, Set the timeout of runtime; 4, test running count
        ICUNIT_GOTO_EQUAL(g_testCount, 4, g_testCount, EXIT); // 4, Here, assert that g_testCount is equal to

        if ((g_ret != LOS_OK) && (g_ret != LOS_ERRNO_SEM_PENDED)) {
            ICUNIT_GOTO_EQUAL(1, 0, g_ret, EXIT);
        }

        /* clear environment */
        ret = LOS_SemDelete(g_usSemID);
        if (g_ret == LOS_ERRNO_SEM_PENDED) {
            ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        } else {
            ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_SEM_INVALID, ret, EXIT);
        }

        TEST_BUSY_DELAY(0, 1, 2); // 2, delay enouge time
        ret = OS_TCB_FROM_TID(g_testTaskID01)->taskStatus;
        ICUNIT_GOTO_NOT_EQUAL(ret & OS_TASK_STATUS_UNUSED, 0, ret, EXIT);
        ret = OS_TCB_FROM_TID(g_testTaskID02)->taskStatus;
        ICUNIT_GOTO_NOT_EQUAL(ret & OS_TASK_STATUS_UNUSED, 0, ret, EXIT);
    }
EXIT:
    LOS_TaskDelete(g_testTaskID01);
    LOS_TaskDelete(g_testTaskID02);
    LOS_SemDelete(g_usSemID);
    return LOS_OK;
}

#endif /* LOSCFG_KERNEL_SMP */

VOID ItSmpLosSem029(VOID) // IT_Layer_ModuleORFeature_No
{
#ifdef LOSCFG_KERNEL_SMP
        TEST_ADD_CASE("ItSmpLosSem029", Testcase, TEST_LOS, TEST_FN_KERNEL_SEM, TEST_LEVEL2, TEST_FUNCTION);
#endif
}
#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
