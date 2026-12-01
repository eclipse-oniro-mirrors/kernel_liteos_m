/*
 * Copyright (c) 2021-2021 Huawei Device Co., Ltd. All rights reserved.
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

#include "osTest.h"
#include "It_los_pm.h"
#include "los_timer.h"
#include "los_sched.h"
#include "los_sched_pri.h"

#define TEST_LOOP 5
static EVENT_CB_S g_pmTestEvent;
static UINT32 g_taskID1, g_taskID2;
static UINT32 g_deviceCount = 0;
static UINT32 g_sysCount = 0;
static volatile UINT32 g_pmTestCount = 0;
static UINT32 g_pmTimeLock = 0;

static UINT32 DeviceSuspend(UINT32 mode)
{
    g_deviceCount++;
    g_testCount++;
    return LOS_OK;
}

static VOID DeviceResume(UINT32 mode)
{
    g_deviceCount--;
    return;
}

static LosPmDevice g_device = {
    .suspend = DeviceSuspend,
    .resume = DeviceResume,
};

static VOID SysResume(VOID)
{
    if (g_sysCount != (UINT32)-1) {
        g_sysCount--;
    }
}

static UINT32 SysSuspend(VOID)
{
    g_testCount++;
    g_sysCount++;

    if ((g_deviceCount != 1) || (g_sysCount != 1)) { /* 2: device count 1: sys count */
        g_sysCount = (UINT32)-1;
    }

    UINT64 timeout = LOS_SchedTickTimeoutNsGet();
    dprintf("pm timeout : %u ns -> %u ticks\n", (UINT32)timeout, (UINT32)(timeout / OS_NS_PER_TICK));
    return ArchEnterSleep();
}

static UINT32 SystemPmEarly(UINT32 mode)
{
    UINT32 ret;

    ICUNIT_ASSERT_EQUAL(mode, LOS_SYS_LIGHT_SLEEP, mode);

    /* 假唤醒保护(循环重入,机理与 Pm002 同源见彼处注释):轮 2 首个 PM 周期可能早于
     * 场景任务创建(内核 g_pmEvent 事件位残留),入口已复位 g_taskID1/2=0,未创建则跳过
     * 挂起,真唤醒后的 PM 轮覆盖不减。 */
    if ((g_taskID1 == 0) || (g_taskID2 == 0)) {
        return LOS_OK;
    }

    ret = LOS_TaskSuspend(g_taskID2);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_TaskSuspend(g_taskID1);
    if (ret != LOS_OK) {
        (VOID)LOS_TaskResume(g_taskID2);
    }
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

static VOID SystemPmLate(UINT32 mode)
{
    UINT32 ret;

    ICUNIT_ASSERT_EQUAL_VOID(mode, LOS_SYS_LIGHT_SLEEP, mode);

    /* 假唤醒配套守卫:early 跳过挂起的空转周期,late 同步跳过恢复。 */
    if ((g_taskID1 == 0) || (g_taskID2 == 0)) {
        return;
    }

    ret = LOS_TaskResume(g_taskID2);
    ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_OK, ret);

    ret = LOS_TaskResume(g_taskID1);
    ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_OK, ret);
}

static LosPmSysctrl g_sysctrl = {
    .early = SystemPmEarly,
    .late = SystemPmLate,
    .normalSuspend = ArchEnterSleep,
    .normalResume = NULL,
    .lightSuspend = SysSuspend,
    .lightResume = SysResume,
};

#define TEST_FLAGS 100
static VOID PmTestTask(VOID)
{
    UINT32 ret;
    UINT32 wakeCount;

    while (1) {
        wakeCount = LOS_PmReadLock();

        ret = LOS_PmSuspend(wakeCount);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ICUNIT_GOTO_NOT_EQUAL(g_testCount, 0, g_sysCount, EXIT);
        ICUNIT_GOTO_EQUAL(g_sysCount, 0, g_sysCount, EXIT);

        g_pmTimeLock = 0;
        g_pmTestCount++;
        if (g_pmTestCount > TEST_LOOP) {
            break;
        }
        dprintf("PmTestTask loop: %u\n", g_pmTestCount);
    }

EXIT:
    g_pmTestCount = TEST_FLAGS;
    (VOID)LOS_EventWrite(&g_pmTestEvent, 0x1); /* 0x1: test exit evnet */
    return;
}

static void TaskSampleEntry2(void)
{
    while (1) {
        LOS_TaskDelay(20); /* sleep 20 ticks */
        if (g_pmTestCount > TEST_LOOP) {
            break;
        }
    }
}

static void TaskSampleEntry1(void)
{
    UINT32 ret;

    while (1) {
        if (g_pmTimeLock == 0) {
            g_pmTimeLock = TEST_FLAGS;
            ret = LOS_PmTimeLockRequest("TaskSampleEntry1", 1000); /* delay 1000 ms */
            ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_OK, ret);

            ret = LOS_PmTimeLockRequest("TaskSampleEntry1", 1000); /* delay 1000 ms */
            ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_ERRNO_PM_ALREADY_LOCK, ret);
        }

        LOS_TaskDelay(50); /* sleep 50 ticks */

        if (g_pmTestCount > TEST_LOOP) {
            break;
        }
    }

    return;
}

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    TSK_INIT_PARAM_S task1 = { 0 };
#ifdef LOSCFG_KERNEL_SMP
    task1.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
    g_sysCount = 0;
    g_deviceCount = 0;
    g_testCount = 0;
    /* 循环重入性修复:与 It_los_pm_002 同款残留(g_pmTestCount 轮 1 EXIT 置 TEST_FLAGS
     * 不复位 + g_pmTimeLock 轮 1 残留),轮 2 致 PmTestTask 秒退并与陈旧任务 ID 交错,
     * SystemPmEarly 挂起报 TSK_NOT_CREATED 后冻结。入口复位使轮 2 与轮 1 等价。 */
    g_pmTestCount = 0;
    g_pmTimeLock = 0;
    /* 场景任务 ID 复位(配套假唤醒守卫):轮 1 尾部 LOS_TaskDelete 后变量残留旧 ID。 */
    g_taskID1 = 0;
    g_taskID2 = 0;
    g_testTaskID01 = 0;

    ret = LOS_EventInit(&g_pmTestEvent);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_PmRegister(LOS_PM_TYPE_DEVICE, &g_device);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_PmRegister(LOS_PM_TYPE_SYSCTRL, &g_sysctrl);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_PmModeSet(LOS_SYS_LIGHT_SLEEP);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    task1.pfnTaskEntry = (TSK_ENTRY_FUNC)PmTestTask;
    task1.uwStackSize = 0x2000; /* 0x2000 pm task stack size */
    task1.pcName = "pmTask";
    task1.usTaskPrio = 5; /* 5: pm task prio */
    ret = LOS_TaskCreate(&g_testTaskID01, &task1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    task1.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskSampleEntry1;
    task1.uwStackSize  = 0x1000; /* 0x1000 task stack size */
    task1.pcName       = "TaskSampleEntry1";
    task1.usTaskPrio   = 10; /* 10: task prio */
    ret = LOS_TaskCreate(&g_taskID1, &task1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    task1.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskSampleEntry2;
    task1.uwStackSize  = 0x1000; /* 0x1000 task stack size */
    task1.pcName       = "TaskSampleEntry2";
    task1.usTaskPrio   = 12; /* 12: task prio */
    ret = LOS_TaskCreate(&g_taskID2, &task1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    (VOID)LOS_EventRead(&g_pmTestEvent, 0xff, LOS_WAITMODE_OR | LOS_WAITMODE_CLR, LOS_WAIT_FOREVER);

    ret = LOS_PmUnregister(LOS_PM_TYPE_DEVICE, &g_device);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 反注册 SYSCTRL(与 Pm001/005/006 对称):漏反注册则测试 sysctrl 泄漏到用例之后,
     * 空闲任务 PM 循环带着 SystemPmEarly/Late 用 g_taskID1/2(任务槽已回收复用)继续
     * 挂起/恢复随机任务,污染后续/下一轮所有用例(同 It_los_pm_002.c 2026-11-23 耐久
     * 轮 2 冻结根因)。*/
    ret = LOS_PmUnregister(LOS_PM_TYPE_SYSCTRL, &g_sysctrl);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_PmModeSet(LOS_SYS_NORMAL_SLEEP);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    (VOID)LOS_TaskDelete(g_taskID1);
    (VOID)LOS_TaskDelete(g_taskID2);
    (VOID)LOS_TaskDelete(g_testTaskID01);
    return LOS_OK;
}

VOID ItLosPm003(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosPm003", TestCase, TEST_LOS, TEST_FN_KERNELEXT_POWER, TEST_LEVEL0, TEST_FUNCTION);
}
