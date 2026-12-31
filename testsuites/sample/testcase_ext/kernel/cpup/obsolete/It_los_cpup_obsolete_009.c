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


#include "It_los_cpup_obsolete.h"

#if defined(LOSCFG_BASE_CORE_CPUP) && defined(LOSCFG_OBSOLETE_API)

static VOID ItCpupObsolete009TaskEntry(VOID)
{
    UINT32 loop = 20;
    while (loop > 0) {
        loop--;
        LOS_TaskDelay(1);
    }
}

#ifdef LOSCFG_CPUP_INCLUDE_IRQ
static VOID ItCpupObsolete009HwiHandler(VOID)
{
}
#endif

/* Summary: CpupUsageMonitor/OsGetIrqCpupArrayBase; expects OK/CPUP_TASK_PTR_NULL/1/..., taskCpup[loop].uwUsage=0. */
static UINT32 TestCase009(VOID)
{
    UINT32 ret;
    UINT32 taskId;
    UINT16 loop;
    UINT16 activeCnt = 0;
    CPUP_INFO_S taskCpup[LOSCFG_BASE_CORE_TSK_LIMIT + 1] = {0};
    TSK_INIT_PARAM_S param = {0};

    (VOID)LOS_TaskDelay(LOSCFG_BASE_CORE_TICK_PER_SECOND + 20);

    ret = LOS_AllTaskCpuUsage(NULL, CPUP_LESS_THAN_1S);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_CPUP_TASK_PTR_NULL, ret);

    ret = LOS_AllTaskCpuUsage(taskCpup, CPUP_LESS_THAN_1S);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    for (loop = 0; loop < (LOSCFG_BASE_CORE_TSK_LIMIT + 1); loop++) {
        if (taskCpup[loop].usStatus != 0) {
            activeCnt++;
            ICUNIT_ASSERT_WITHIN_EQUAL(taskCpup[loop].uwUsage, 0, LOS_CPUP_PRECISION,
                                       taskCpup[loop].uwUsage);
        }
    }
    ICUNIT_ASSERT_EQUAL((activeCnt >= 2), 1, activeCnt);

    (VOID)memset_s(taskCpup, sizeof(taskCpup), 0, sizeof(taskCpup));
    ret = LOS_AllTaskCpuUsage(taskCpup, CPUP_IN_1S);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    for (loop = 0; loop < (LOSCFG_BASE_CORE_TSK_LIMIT + 1); loop++) {
        ICUNIT_ASSERT_WITHIN_EQUAL(taskCpup[loop].uwUsage, 0, LOS_CPUP_PRECISION, taskCpup[loop].uwUsage);
    }

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)ItCpupObsolete009TaskEntry;
    param.uwStackSize = OS_TSK_TEST_STACK_SIZE;
    param.pcName = "ItCpupObsolete009";
    param.usTaskPrio = TASK_PRIO_TEST + 2;
    param.uwResved = LOS_TASK_STATUS_DETACHED;
    ret = LOS_TaskCreate(&taskId, &param);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_IN_10S, taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_IN_1S, taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_LESS_THAN_1S, taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_CpupUsageMonitor(SYS_CPU_USAGE, CPUP_IN_1S, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_CpupUsageMonitor(SYS_CPU_USAGE, CPUP_LESS_THAN_1S, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    UINT32 wait;
    for (wait = 0; wait < 100; wait++) {
        if (LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_IN_10S, taskId) == OS_ERROR) {
            break;
        }
        LOS_TaskDelay(1);
    }

    ret = LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_IN_10S, taskId);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERROR, ret);

#ifdef LOSCFG_CPUP_INCLUDE_IRQ
    {
        CPUP_INFO_S irqCpup[LOSCFG_PLATFORM_HWI_LIMIT] = {0};
        OsIrqCpupCB *irqBase = OsGetIrqCpupArrayBase();
        UINT32 irqIndex = HWI_NUM_TEST;

        ICUNIT_ASSERT_NOT_EQUAL(irqBase, NULL, 0);

        ret = LOS_HwiCreate(HWI_NUM_TEST, 1, 0, (HWI_PROC_FUNC)ItCpupObsolete009HwiHandler, NULL);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        TestHwiTrigger(HWI_NUM_TEST);
        LOS_TaskDelay(1);
        (VOID)LOS_HwiDelete(HWI_NUM_TEST, NULL);

        ICUNIT_ASSERT_NOT_EQUAL(irqBase[irqIndex].status, 0, irqBase[irqIndex].status);
        ICUNIT_ASSERT_NOT_EQUAL(irqBase[irqIndex].count, 0, (UINT32)irqBase[irqIndex].count);

        ret = LOS_GetAllIrqCpuUsage(CPUP_IN_10S, irqCpup);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        ret = LOS_GetAllIrqCpuUsage(CPUP_IN_1S, irqCpup);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

        for (loop = 0; loop < LOSCFG_PLATFORM_HWI_LIMIT; loop++) {
            irqCpup[loop].usStatus = 0;
            irqCpup[loop].uwUsage = 0;
        }

        ret = LOS_GetAllIrqCpuUsage(CPUP_LESS_THAN_1S, irqCpup);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

        for (loop = 0; loop < LOSCFG_PLATFORM_HWI_LIMIT; loop++) {
            if (irqCpup[loop].usStatus != 0) {
                ICUNIT_ASSERT_WITHIN_EQUAL(irqCpup[loop].uwUsage, 0, LOS_CPUP_PRECISION,
                                           irqCpup[loop].uwUsage);
            }
        }
    }
#endif

    return LOS_OK;
}

VOID ItLosCpupObsolete009(VOID)
{
    TEST_ADD_CASE("ItLosCpupObsolete009", TestCase009, TEST_LOS, TEST_FN_KERNEL_CPUP, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
