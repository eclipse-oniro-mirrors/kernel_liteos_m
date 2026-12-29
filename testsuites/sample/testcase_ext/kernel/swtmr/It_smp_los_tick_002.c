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
/* 用例简要描述: ItSmpLosTick002 软件定时器回调在启动核执行（每核 swtmr 任务归属） */
#include "It_los_swtmr.h"
#ifdef LOSCFG_KERNEL_SMP

static volatile UINT32 g_cbCpu = 0xFF;

static void SwtmrF02(UINT32 arg)
{
    g_cbCpu = ArchCurrCpuid();
}

static void TickF02(void)
{
    UINT32 swTmrId;
    UINT32 ret;
    ret = LOS_SWTMR_CREATE(10, LOS_SWTMR_MODE_ONCE, (SWTMR_PROC_FUNC)SwtmrF02, &swTmrId, 0);
    if (ret != LOS_OK) { return; }
    ret = LOS_SwtmrStart(swTmrId);
    if (ret != LOS_OK) { return; }
    /* 帮手在核 other 启动：回调应跑在核 other 的 swtmr 任务 */
    LOS_TaskDelay(30);
    (void)LOS_SwtmrDelete(swTmrId);
}

static UINT32 Testcase(void)
{
    TSK_INIT_PARAM_S testTask;
    UINT32 ret, taskId;
    UINT32 other = (ArchCurrCpuid() + 1) % LOSCFG_KERNEL_CORE_NUM;

    g_cbCpu = 0xFF;
    (void)memset_s(&testTask, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    testTask.pfnTaskEntry = (TSK_ENTRY_FUNC)TickF02;
    testTask.usTaskPrio = TASK_PRIO_TEST_TASK - 1;
    testTask.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    testTask.pcName = "smp_tick_002";
    testTask.usCpuAffiMask = CPUID_TO_AFFI_MASK(other);
    ret = LOS_TaskCreate(&taskId, &testTask);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    {
        UINT64 tEnd = TestTickCountGet() + 200;
        while (g_cbCpu == 0xFF && TestTickCountGet() < tEnd) { }
    }
    ICUNIT_ASSERT_EQUAL(g_cbCpu, other, g_cbCpu);   /* 回调核 = 启动核 */
    return LOS_OK;
}

VOID ItSmpLosTick002(void)
{
    TEST_ADD_CASE("ItSmpLosTick002", Testcase, TEST_LOS, TEST_FN_KERNEL_SWTMR, TEST_LEVEL2, TEST_FUNCTION);
}
#endif

