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

#include "It_los_event.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/*
 * Ported from liteos_a testsuites event It_smp_*.c.
 * Adaptations: LOSCFG_KERNEL_SMP body gate (UP builds compile an empty
 * registration stub); HalIrqSetAffinity -> LOS_HwiSetAffinity (public API,
 * GICv2 ITARGETSR byte write = liteos_a gic_v2.c:63 semantics);
 * TEST_HwiClear/TEST_HwiDelete -> TestHwiClear/TestHwiDelete; atomic
 * counter arg cast; g_pevent->g_pevent. Shared helpers live in osTest.c.
 */
#ifdef LOSCFG_KERNEL_SMP

static UINT32 g_ret = 0;

static VOID TaskF02(VOID)
{
    UINT32 ret, i;
    (VOID)LOS_AtomicInc((Atomic *)&g_testCount);

    for (i = 0; i < TRandom() % 500; i++) { // Random values of 0 to 500
    }

    ret = LOS_EventWrite(&g_pevent, 0x10); // write 1 event
    ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_OK, ret);

    (VOID)LOS_AtomicInc((Atomic *)&g_testCount);

    TestDumpCpuid();
    return;
}

static VOID TaskF01(VOID)
{
    UINT32 ret;

    (VOID)LOS_AtomicInc((Atomic *)&g_testCount);
    ret = LOS_EventRead(&g_pevent, 0x11, LOS_WAITMODE_OR, LOS_WAIT_FOREVER); // wait 2 event with OR mode

    g_ret |= ret;

    (VOID)LOS_AtomicInc((Atomic *)&g_testCount);

    TestDumpCpuid();
    return;
}

/* Summary: EventInit/EventWrite/EventDestroy(&g_pevent); expects OK, 1=0, g_testCount 4. */
static UINT32 Testcase(VOID)
{
    UINT32 ret, currCpuid, i, j;
    TSK_INIT_PARAM_S testTask;
    LosTaskCB *cb = NULL;
    (VOID)cb;

    currCpuid = (ArchCurrCpuid() + 1) % (LOSCFG_KERNEL_CORE_NUM);

    for (i = 0; i < LOOP; i++) {
        g_testCount = 0;
        g_ret = 0; /* per-round: the reader wakes on whichever write lands first */
        g_pevent.uwEventID = 0;
        ret = LOS_EventInit(&g_pevent);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

        TEST_TASK_PARAM_INIT_AFFI(testTask, "it_event_028_task1", TaskF01, TASK_PRIO_TEST - 1,
            CPUID_TO_AFFI_MASK(ArchCurrCpuid())); // current cpu
        ret = LOS_TaskCreate(&g_testTaskID01, &testTask);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

        TEST_TASK_PARAM_INIT_AFFI(testTask, "it_event_028_task2", TaskF02, TASK_PRIO_TEST - 1,
            CPUID_TO_AFFI_MASK(currCpuid)); // other cpu
        ret = LOS_TaskCreate(&g_testTaskID02, &testTask);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

        TEST_BUSY_DELAY(g_testCount, 2, 1000);

        for (j = 0; j < TRandom() % 500; j++) { // Random values of 0 to 500
        }

        TEST_BUSY_DELAY(g_testCount, 4, 1000);

        ICUNIT_GOTO_EQUAL(g_testCount, 4, g_testCount, EXIT); // 4, Here, assert that g_testCount is equal to 4.

        /* SMP-adapt: write the second event only after the reader consumed
         * the first one. LOS_EventRead re-polls uwEventID when the woken
         * task resumes, so a second write landing between the remote-core
         * wake and that poll makes the reader return the OR of both writes
         * (0x11) -- legal OR-mode behavior, but not what this case
         * asserts. */
        ret = LOS_EventWrite(&g_pevent, 0x01); // write another event
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        if ((g_ret != 0x10) && (g_ret != 0x01)) {
            ICUNIT_GOTO_EQUAL(1, 0, g_ret, EXIT);
        }

    #ifdef LOSCFG_KERNEL_SMP
    /* SMP-adapt: settle so both tasks finish TestDumpCpuid() and exit
     * before their TCB status is checked below; count==4 only proves
     * their last increment. */
    LOS_TaskDelay(10);
#endif
    ret = LOS_EventDestroy(&g_pevent);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

        ret = OS_TCB_FROM_TID(g_testTaskID01)->taskStatus;
        ICUNIT_GOTO_NOT_EQUAL((ret & OS_TASK_STATUS_UNUSED) || (ret == 0), 0, ret, EXIT);
        ret = OS_TCB_FROM_TID(g_testTaskID02)->taskStatus;
        ICUNIT_GOTO_NOT_EQUAL((ret & OS_TASK_STATUS_UNUSED) || (ret == 0), 0, ret, EXIT);
    }

EXIT:
    LOS_TaskDelete(g_testTaskID01);
    LOS_TaskDelete(g_testTaskID02);
    LOS_EventDestroy(&g_pevent);
    return LOS_OK;
}

#endif /* LOSCFG_KERNEL_SMP */

VOID ItSmpLosEvent028(VOID) // IT_Layer_ModuleORFeature_No
{
#ifdef LOSCFG_KERNEL_SMP
        TEST_ADD_CASE("ItSmpLosEvent028", Testcase, TEST_LOS, TEST_FN_KERNEL_EVENT, TEST_LEVEL2, TEST_FUNCTION);
#endif
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
