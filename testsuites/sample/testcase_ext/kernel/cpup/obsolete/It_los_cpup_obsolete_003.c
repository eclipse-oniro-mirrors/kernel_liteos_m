/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2022 Huawei Device Co., Ltd. All rights reserved.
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

/*
 * ItLosCpupObsolete003 - task sampling wired into scheduler
 *
 * Tests: a task that actually ran must report non-zero cpup via
 *        LOS_TaskCpuUsage. The obsolete implementation has no reset, so the
 *        share covers the whole uptime and is only asserted to be non-zero.
 * Guards: if the switch hook stops closing/opening the task cycle count,
 *         the busy task's allTime stays 0 and cpup == 0.
 */

#include "It_los_cpup_obsolete.h"

#if defined(LOSCFG_BASE_CORE_CPUP) && defined(LOSCFG_OBSOLETE_API)

static VOID ItCpupObsoleteSampleTaskEntry(VOID)
{
    while (1) {
    }
}

/* Summary: TaskCpuUsage(taskId); expects OK, taskCpup!=0. */
static UINT32 TestCase003(VOID)
{
    UINT32 ret;
    UINT32 taskId;
    UINT32 taskCpup;
    UINT32 historyCpup;
    TSK_INIT_PARAM_S param = {0};
#ifdef LOSCFG_KERNEL_SMP
    param.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)ItCpupObsoleteSampleTaskEntry;
    param.uwStackSize = OS_TSK_TEST_STACK_SIZE;
    param.pcName = "ItCpupObsolete003";
    param.usTaskPrio = TASK_PRIO_TEST + 2;
    ret = LOS_TaskCreate(&taskId, &param);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    LOS_TaskDelay(120);

    taskCpup = LOS_TaskCpuUsage(taskId);
    historyCpup = LOS_HistoryTaskCpuUsage(taskId, CPUP_LESS_THAN_1S);
    ret = LOS_TaskDelete(taskId);

    ICUNIT_ASSERT_NOT_EQUAL(taskCpup, 0, taskCpup);
    ICUNIT_ASSERT_WITHIN_EQUAL(historyCpup, 0, LOS_CPUP_PRECISION, historyCpup);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosCpupObsolete003(VOID)
{
    TEST_ADD_CASE("ItLosCpupObsolete003", TestCase003, TEST_LOS, TEST_FN_KERNEL_CPUP, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
