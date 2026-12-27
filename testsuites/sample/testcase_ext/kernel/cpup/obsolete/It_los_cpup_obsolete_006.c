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
 * ItLosCpupObsolete006 - cpup distinguishes load levels
 *
 * Tests: a CPU-heavy task (tight loop) reports usage more than 2x a
 *        CPU-light task (delay-bound) of higher priority. The busy task
 *        burns cycles between the light task's wakeups, so busyAll >> lightAll.
 * Guards: if unification makes cpup stop differentiating tasks (e.g. every
 *         task attributed the same allTime), busy <= light*2.
 */

#include "It_los_cpup_obsolete.h"

#if defined(LOSCFG_BASE_CORE_CPUP) && defined(LOSCFG_OBSOLETE_API)

static VOID ItCpupObsoleteBusyEntry(VOID)
{
    while (1) {
    }
}

static VOID ItCpupObsoleteLightEntry(VOID)
{
    while (1) {
        LOS_TaskDelay(1);
    }
}

static UINT32 TestCase006(VOID)
{
    UINT32 ret;
    UINT32 busyID;
    UINT32 lightID;
    UINT32 busyCpup;
    UINT32 lightCpup;
    TSK_INIT_PARAM_S param = {0};
#ifdef LOSCFG_KERNEL_SMP
    param.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif

    param.uwStackSize = OS_TSK_TEST_STACK_SIZE;

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)ItCpupObsoleteBusyEntry;
    param.pcName = "ItCpupObsolete006B";
    param.usTaskPrio = TASK_PRIO_TEST + 2;
    ret = LOS_TaskCreate(&busyID, &param);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)ItCpupObsoleteLightEntry;
    param.pcName = "ItCpupObsolete006L";
    param.usTaskPrio = TASK_PRIO_TEST;
    ret = LOS_TaskCreate(&lightID, &param);
    if (ret != LOS_OK) {
        (VOID)LOS_TaskDelete(busyID);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    }

    LOS_TaskDelay(120);

    busyCpup = LOS_TaskCpuUsage(busyID);
    lightCpup = LOS_TaskCpuUsage(lightID);
    ret = LOS_TaskDelete(busyID);
    if (ret == LOS_OK) {
        ret = LOS_TaskDelete(lightID);
    }

    ICUNIT_ASSERT_WITHIN_EQUAL(busyCpup, 1, LOS_CPUP_PRECISION, busyCpup);

    if (busyCpup <= lightCpup * 2) {
        ICunitSaveErr(__LINE__, (iiUINT32)busyCpup);
        return 1;
    }

    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosCpupObsolete006(VOID)
{
    TEST_ADD_CASE("ItLosCpupObsolete006", TestCase006, TEST_LOS, TEST_FN_KERNEL_CPUP, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
