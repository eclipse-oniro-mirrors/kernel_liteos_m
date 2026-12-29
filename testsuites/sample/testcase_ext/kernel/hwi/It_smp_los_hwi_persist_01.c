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
/* 用例简要描述: ItSmpLosHwiPersist01 SPI 路由持久态：绑核 N 后中断只在核 N 响应（ITARGETSR 持久） */
#include "It_smp_hwi.h"
#ifdef LOSCFG_KERNEL_SMP

static volatile UINT32 g_cntCoreA = 0;
static volatile UINT32 g_cntCoreB = 0;

static VOID HwiF06(UINT32 arg)
{
    TestHwiClear(HWI_NUM_TEST);
    if (ArchCurrCpuid() == 0) {
        g_cntCoreA = g_cntCoreA + 1;
    } else {
        g_cntCoreB = g_cntCoreB + 1;
    }
}

static void PersF06(void)
{
    /* 绑核 B 的帮手：等待中断到达（若路由正确，仅其所在核响应） */
    UINT64 tEnd = TestTickCountGet() + 100;
    while (TestTickCountGet() < tEnd) { }
}

static UINT32 Testcase(void)
{
    TSK_INIT_PARAM_S testTask;
    UINT32 ret, taskId;
    UINT32 other = (ArchCurrCpuid() + 1) % LOSCFG_KERNEL_CORE_NUM;
    volatile UINT32 *cntOther, *cntSelf;

    g_cntCoreA = 0;
    g_cntCoreB = 0;

    TestHwiClear(HWI_NUM_TEST);
    ret = LOS_HwiCreate(HWI_NUM_TEST, 1, 0, (HWI_PROC_FUNC)HwiF06, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(other));   /* 显式绑另一核 */
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    (void)memset_s(&testTask, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    testTask.pfnTaskEntry = (TSK_ENTRY_FUNC)PersF06;
    testTask.usTaskPrio = TASK_PRIO_TEST_TASK - 1;
    testTask.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    testTask.pcName = "smp_hwi_p06";
    testTask.usCpuAffiMask = CPUID_TO_AFFI_MASK(other);
    ret = LOS_TaskCreate(&taskId, &testTask);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 本核触发（软 pend）：持久路由应让 ISR 只在 other 核执行 */
    TestHwiTrigger(HWI_NUM_TEST);
    {
        UINT64 tEnd = TestTickCountGet() + 150;
        while (TestTickCountGet() < tEnd) { }
    }
    cntOther = (other == 0) ? &g_cntCoreA : &g_cntCoreB;
    cntSelf  = (other == 0) ? &g_cntCoreB : &g_cntCoreA;
    ICUNIT_ASSERT_EQUAL(*cntOther, 1, *cntOther);   /* 路由核响应恰一次 */
    ICUNIT_ASSERT_EQUAL(*cntSelf, 0, *cntSelf);     /* 触发核不响应 */

    TestHwiDelete(HWI_NUM_TEST);
    return LOS_OK;
}

VOID ItSmpLosHwiPersist01(void)
{
    TEST_ADD_CASE("ItSmpLosHwiPersist01", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL2, TEST_FUNCTION);
}
#endif

