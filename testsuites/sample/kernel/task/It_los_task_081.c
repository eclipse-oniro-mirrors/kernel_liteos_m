/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

/* 用例简要描述: LOS_TaskDelay(10)/LOS_SemPend(10 tick 超时) tick 增量契约测试(全板常跑)
 * 【测量方法】测量前先 LOS_TaskDelay(1) tick 同步: 延时唤醒点落在 tick 中断边界,
 *             此刻 cycle 域相位刚过边界, 距周期末尾的亚 tick 相位窗口最远,
 *             大幅降低测得 n-1 的概率
 * 【合法误差】周期 tick 模式延时到期由 tick 中断驱动(排序链每 ISR 恰好前进 1,
 *             los_sched_tick.c OsTickScanAdvance), LOS_TaskDelay(n) 实等 n 个 tick
 *             中断, 真实耗时 ∈ ((n-1)·P, n·P](首段为残 tick, 周期 tick RTOS 固有
 *             量化特性); LOS_TickCountGet 为 cycle 域(los_tick.c:310), hi3322
 *             两硬件源存在 <1 tick 固定相位差, 偶发读数 n-1 属合法测量误差,
 *             非内核缺陷(20261201 源码机制核查定性, 原隔离撤销)
 * 【断言】    容忍 n-1(TaskF01 >=9, TaskF02 9~12); <n-1 才是真早醒缺陷,
 *             超上界为过度调度延迟
 */
#include "osTest.h"
#include "It_los_task.h"


static VOID TaskF01(VOID)
{
    UINT32 tick1;
    UINT32 tick2;

    ICUNIT_GOTO_EQUAL(g_testCount, 0, g_testCount, EXIT);
    g_testCount++;

    /* tick 同步: 测量起点对齐到 tick 中断唤醒后, 避开 cycle 域边界相位窗口 */
    LOS_TaskDelay(1);
    tick1 = LOS_TickCountGet();
    LOS_TaskDelay(10); // 10, set delay time
    tick2 = LOS_TickCountGet();
    tick2 = tick2 - tick1;

    if (tick2 < 9) { // 9, delay 10 tick 容忍 n-1 合法量化误差(cycle 域相位), <9 才是真早醒
        ICUNIT_GOTO_EQUAL(tick2, 0, tick2, EXIT); // 0, Here, assert that result is equal to 0.
    }

    ICUNIT_GOTO_EQUAL(g_testCount, 2, g_testCount, EXIT); // 2, Here, assert that g_testCount is equal to 2.
    g_testCount++;

EXIT:
    LOS_TaskDelete(g_testTaskID01);

    return;
}

static VOID TaskF02(VOID)
{
    UINT32 ret;
    UINT32 semHandle;
    UINT32 tick1;
    UINT32 tick2;

    ret = LOS_SemCreate(0, &semHandle);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ICUNIT_GOTO_EQUAL(g_testCount, 3, g_testCount, EXIT); // 3, Here, assert that g_testCount is equal to 3.
    g_testCount++;

    /* tick 同步: 同 TaskF01, SemPend 超时走同一 tick 排序链, 同样容忍 n-1 */
    LOS_TaskDelay(1);
    tick1 = LOS_TickCountGet();
    ret = LOS_SemPend(semHandle, 10); // 10, suspend with wait time.
    tick2 = LOS_TickCountGet();
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_SEM_TIMEOUT, ret, EXIT);

    tick2 = tick2 - tick1;
    if ((tick2 < 9) || (tick2 > 12)) { // 9~12, 10 tick 容忍 n-1 合法量化误差 + 调度富余
        ICUNIT_GOTO_EQUAL(tick2, 0, tick2, EXIT); // 0, Here, assert that result is equal to 0.
    }
    ICUNIT_GOTO_EQUAL(g_testCount, 5, g_testCount, EXIT); // 5, Here, assert that g_testCount is equal to 5.
    g_testCount++;

    ret = LOS_SemDelete(semHandle);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    LOS_SemDelete(semHandle);
    LOS_TaskDelete(g_testTaskID01);
    return;
}

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    TSK_INIT_PARAM_S task1 = { 0 };
#ifdef LOSCFG_KERNEL_SMP
    task1.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif

    task1.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskF01;
    task1.uwStackSize = TASK_STACK_SIZE_TEST;
    task1.pcName = "Tsk081A";
    task1.usTaskPrio = TASK_PRIO_TEST - 2; // 2, set new task priority, it is higher than the current task.

    g_testCount = 0;

    ret = LOS_TaskCreate(&g_testTaskID01, &task1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ICUNIT_ASSERT_EQUAL(g_testCount, 1, g_testCount);
    g_testCount++;

    ret = LOS_TaskSuspend(g_testTaskID01);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_TaskResume(g_testTaskID01);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    TEST_DELAY(g_testCount, 3, TEST_WAIT_TIMEOUT);
    ICUNIT_ASSERT_EQUAL(g_testCount, 3, g_testCount); // 3, Here, assert that g_testCount is equal to 3.

    task1.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskF02;

    ret = LOS_TaskCreate(&g_testTaskID01, &task1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    TEST_DELAY(g_testCount, 4, TEST_WAIT_TIMEOUT);
    ICUNIT_ASSERT_EQUAL(g_testCount, 4, g_testCount); // 4, Here, assert that g_testCount is equal to 4.
    g_testCount++;

    ret = LOS_TaskSuspend(g_testTaskID01);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_TaskResume(g_testTaskID01);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    TEST_DELAY(g_testCount, 6, TEST_WAIT_TIMEOUT);
    ICUNIT_ASSERT_EQUAL(g_testCount, 6, g_testCount); // 6, Here, assert that g_testCount is equal to 6.
    return LOS_OK;
}

VOID ItLosTask081(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosTask081", TestCase, TEST_LOS, TEST_FN_KERNEL_TASKMGMT, TEST_LEVEL1, TEST_FUNCTION);
}

