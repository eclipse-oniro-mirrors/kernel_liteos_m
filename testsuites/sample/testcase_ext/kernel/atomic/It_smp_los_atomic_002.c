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
/* 用例简要描述: ItSmpLosAtomic002 双核同时 CAS 同一初值恰一成功（竞争唯一性） */
#include "it_los_atomic.h"
#ifdef LOSCFG_KERNEL_SMP

static Atomic g_atmVal = 0;
static volatile INT32 g_casWin = 0;
static volatile INT32 g_loserDone = 0;

static void AtmF02(void)
{
    /* 败方（晚到）：值已 1，CAS(1,0) 必失败 */
    if (LOS_AtomicCmpXchg32bits(&g_atmVal, 1, 0)) {
        LOS_AtomicInc((Atomic *)&g_casWin);
    }
    LOS_AtomicInc((Atomic *)&g_loserDone);
}

static UINT32 Testcase(void)
{
    TSK_INIT_PARAM_S testTask;
    UINT32 ret, taskId;
    UINT32 other = (ArchCurrCpuid() + 1) % LOSCFG_KERNEL_CORE_NUM;

    g_atmVal = 0;
    g_casWin = 0;
    g_loserDone = 0;

    (void)memset_s(&testTask, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    testTask.pfnTaskEntry = (TSK_ENTRY_FUNC)AtmF02;
    testTask.usTaskPrio = TASK_PRIO_TEST_TASK - 1;
    testTask.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    testTask.pcName = "smp_atm_002";
    testTask.usCpuAffiMask = CPUID_TO_AFFI_MASK(other);
    ret = LOS_TaskCreate(&taskId, &testTask);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 胜方（先到）：初值 0，CAS(0,1) 必成功 */
    if (LOS_AtomicCmpXchg32bits(&g_atmVal, 1, 0)) {
        LOS_AtomicInc((Atomic *)&g_casWin);
    }
    {
        UINT64 tEnd = TestTickCountGet() + 50;
        while (g_loserDone == 0 && TestTickCountGet() < tEnd) { }
    }
    ICUNIT_ASSERT_EQUAL(g_casWin, 1, g_casWin);          /* 恰一胜：胜方成功+败方失败 */
    ICUNIT_ASSERT_EQUAL(LOS_AtomicRead(&g_atmVal), 1, LOS_AtomicRead(&g_atmVal));
    return LOS_OK;
}

VOID ItSmpLosAtomic002(void)
{
    TEST_ADD_CASE("ItSmpLosAtomic002", Testcase, TEST_LOS, TEST_FN_KERNEL_DATASTRUCT, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
