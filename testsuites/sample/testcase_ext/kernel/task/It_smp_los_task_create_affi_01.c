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
/* 用例简要描述: ItSmpLosTaskCreateAffi01 创建时亲和性掩码严格校验（!1298 65d37e3c） */
#include "It_los_task.h"
#ifdef LOSCFG_KERNEL_SMP

static UINT32 g_affiSem = 0xFFFF;

/* 高优先级任务，创建后会在 LOS_TaskCreate 返回前抢占运行。
 * 先等信号量，保证用例读完掩码时任务仍然存在。 */
static void AffiF01(void)
{
    /* 高优先级任务，创建后会在 LOS_TaskCreate 返回前抢占运行。
     * 一直阻塞在这里不退出，由用例显式删除，保证读掩码时任务仍在。 */
    while (1) {
        (VOID)LOS_SemPend(g_affiSem, LOS_WAIT_FOREVER);
    }
}

static UINT32 Testcase(void)
{
    TSK_INIT_PARAM_S testTask;
    UINT32 ret, taskId;

    (void)memset_s(&testTask, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    testTask.pfnTaskEntry = (TSK_ENTRY_FUNC)AffiF01;
    testTask.usTaskPrio = TASK_PRIO_TEST_TASK - 1;
    testTask.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    testTask.pcName = "smp_tsk_affi";

    ret = LOS_SemCreate(0, &g_affiSem);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    testTask.usCpuAffiMask = 0;                       /* 0=未指定：允许 */
    ret = LOS_TaskCreate(&taskId, &testTask);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_TaskDelete(taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    testTask.usCpuAffiMask = 0x4;                    /* 无有效核位：拒绝 */
    ret = LOS_TaskCreate(&taskId, &testTask);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* 含有效核位即可；越界位不拒绝，保存时过滤掉 */
    testTask.usCpuAffiMask = (UINT16)0xFFFF;
    ret = LOS_TaskCreate(&taskId, &testTask);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(LOS_TaskCpuAffiGet(taskId), (UINT16)LOSCFG_KERNEL_CPU_MASK, LOS_TaskCpuAffiGet(taskId));
    ret = LOS_TaskDelete(taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    testTask.usCpuAffiMask = 0x1;                    /* 有效：允许 */
    ret = LOS_TaskCreate(&taskId, &testTask);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_TaskDelete(taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    (VOID)LOS_SemDelete(g_affiSem);
    return LOS_OK;
}

VOID ItSmpLosTaskCreateAffi01(void)
{
    TEST_ADD_CASE("ItSmpLosTaskCreateAffi01", Testcase, TEST_LOS, TEST_FN_KERNEL_TASKMGMT, TEST_LEVEL1, TEST_FUNCTION);
}
#endif

