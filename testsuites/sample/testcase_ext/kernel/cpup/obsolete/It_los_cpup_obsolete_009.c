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
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * ItLosCpupObsolete009 - LOS_AllTaskCpuUsage / LOS_GetAllIrqCpuUsage / LOS_CpupUsageMonitor 补覆盖
 *
 * 覆盖点(kernel/extended/cpup/obsolete/los_cpup.c):
 *  - LOS_AllTaskCpuUsage:
 *      NULL 出参 → LOS_ERRNO_CPUP_TASK_PTR_NULL;
 *      旧实现独有的 CPUP_LESS_THAN_1S 档与 CPUP_IN_1S 档全量查询 → LOS_OK, 出参范围校验。
 *  - LOS_CpupUsageMonitor:
 *      TASK_CPU_USAGE 合法任务三档成功; SYS_CPU_USAGE 补 CPUP_IN_1S/CPUP_LESS_THAN_1S 两档(001 仅测 IN_10S);
 *      已退出任务 → OS_ERROR。
 *  - LOS_GetAllIrqCpuUsage(仅 LOSCFG_CPUP_INCLUDE_IRQ=1 编译):
 *      触发一个测试中断后, OsGetIrqCpupArrayBase() 中该中断的条目被标记使用且计数非零;
 *      三档 mode → LOS_OK, 出参范围校验。
 * 旧实现没有 LOS_AllCpuUsage 与 LOS_CpupReset, 原用例的对应段落替换为以上覆盖。
 */

#include "It_los_cpup_obsolete.h"

#if defined(LOSCFG_BASE_CORE_CPUP) && defined(LOSCFG_OBSOLETE_API)

static VOID ItCpupObsolete009TaskEntry(VOID)
{
    UINT32 loop = 20; /* 20: 约 20 tick 采样窗口(足够 Monitor 完成),递减归零自然退出 */
    while (loop > 0) {
        loop--;
        LOS_TaskDelay(1);
    }
    /* detached 属性(创建时 uwResved=LOS_TASK_STATUS_DETACHED): 退出后内核自回收,主任务无需 delete */
}

#ifdef LOSCFG_CPUP_INCLUDE_IRQ
static VOID ItCpupObsolete009HwiHandler(VOID)
{
}
#endif

/* 用例简要描述: LOS_AllTaskCpuUsage 入参+两档出参,LOS_CpupUsageMonitor 补 mode 档位与已退出任务路径,
   LOS_GetAllIrqCpuUsage 由测试中断触达 */
static UINT32 TestCase009(VOID)
{
    UINT32 ret;
    UINT32 taskId;
    UINT16 loop;
    UINT16 activeCnt = 0;
    CPUP_INFO_S taskCpup[LOSCFG_BASE_CORE_TSK_LIMIT + 1] = {0};
    TSK_INIT_PARAM_S param = {0};

    /* 旧实现的历史采样在任务切换时惰性推进: 先等 1 秒多, 保证查询时至少推进过一次 */
    (VOID)LOS_TaskDelay(LOSCFG_BASE_CORE_TICK_PER_SECOND + 20);

    /* F-Inv: NULL 出参 → LOS_ERRNO_CPUP_TASK_PTR_NULL */
    ret = LOS_AllTaskCpuUsage(NULL, CPUP_LESS_THAN_1S);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_CPUP_TASK_PTR_NULL, ret);

    /* F-Nor: <1s 档全量查询 → LOS_OK */
    ret = LOS_AllTaskCpuUsage(taskCpup, CPUP_LESS_THAN_1S);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 出参校验: 系统已运行,任务表中至少 idle+当前任务 2 个有效条目;
       每个有效条目的 usage 必在 [0,LOS_CPUP_PRECISION] */
    for (loop = 0; loop < (LOSCFG_BASE_CORE_TSK_LIMIT + 1); loop++) {
        if (taskCpup[loop].usStatus != 0) {
            activeCnt++;
            ICUNIT_ASSERT_WITHIN_EQUAL(taskCpup[loop].uwUsage, 0, LOS_CPUP_PRECISION,
                                       taskCpup[loop].uwUsage);
        }
    }
    ICUNIT_ASSERT_EQUAL((activeCnt >= 2), 1, activeCnt);

    /* F-Nor: 1s 档全量查询 → LOS_OK, 出参范围校验 */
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
    param.uwResved = LOS_TASK_STATUS_DETACHED; /* detached: Entry 递减退出后内核自回收(自删除) */
    ret = LOS_TaskCreate(&taskId, &param);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 活窗口(delay(2)后任务仍余 ~18 tick): Monitor 三档+SYS 两档在此期间完成 */
    /* F-Nor: TASK_CPU_USAGE 合法任务三档 mode 全部成功 */
    ret = LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_IN_10S, taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_IN_1S, taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_LESS_THAN_1S, taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* F-Nor: SYS_CPU_USAGE 补 1S/<1s 两档(001 仅测 IN_10S) */
    ret = LOS_CpupUsageMonitor(SYS_CPU_USAGE, CPUP_IN_1S, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_CpupUsageMonitor(SYS_CPU_USAGE, CPUP_LESS_THAN_1S, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 轮询等 detached 任务自然退出(自回收), 上限 100 tick */
    UINT32 wait;
    for (wait = 0; wait < 100; wait++) {
        if (LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_IN_10S, taskId) == OS_ERROR) {
            break; /* UNUSED = 已退出自回收 */
        }
        LOS_TaskDelay(1);
    }

    /* F-Inv: TASK_CPU_USAGE 已退出任务 → OS_ERROR */
    ret = LOS_CpupUsageMonitor(TASK_CPU_USAGE, CPUP_IN_10S, taskId);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERROR, ret);

#ifdef LOSCFG_CPUP_INCLUDE_IRQ
    {
        CPUP_INFO_S irqCpup[LOSCFG_PLATFORM_HWI_LIMIT] = {0};
        OsIrqCpupCB *irqBase = OsGetIrqCpupArrayBase();
        /* 旧实现的 IRQ 数组按外部中断号索引(内核传入的异常号已被它减去 OS_SYS_VECTOR_CNT) */
        UINT32 irqIndex = HWI_NUM_TEST;

        /* F-Pos: IRQ 统计数组基址非空 */
        ICUNIT_ASSERT_NOT_EQUAL(irqBase, NULL, 0);

        /* 注册并触发一个测试中断, 让 IRQ 统计钩子真实执行 */
        ret = LOS_HwiCreate(HWI_NUM_TEST, 1, 0, (HWI_PROC_FUNC)ItCpupObsolete009HwiHandler, NULL);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        TestHwiTrigger(HWI_NUM_TEST);
        LOS_TaskDelay(1); /* 1, delay ticks: 让出 CPU, 确保中断处理函数已执行 */
        (VOID)LOS_HwiDelete(HWI_NUM_TEST, NULL);

        /* F-Pos: 该中断的统计条目已标记使用且采样计数非零 */
        ICUNIT_ASSERT_NOT_EQUAL(irqBase[irqIndex].status, 0, irqBase[irqIndex].status);
        ICUNIT_ASSERT_NOT_EQUAL(irqBase[irqIndex].count, 0, (UINT32)irqBase[irqIndex].count);

        /* F-Nor: 三档 mode 全部返回 LOS_OK */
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

        /* 出参校验: IRQ 段活跃条目(若有)usage 必在 [0,PRECISION] */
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
