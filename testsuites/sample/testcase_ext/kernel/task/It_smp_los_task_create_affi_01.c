/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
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

