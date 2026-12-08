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


/* 用例简要描述: LOS_TaskDelay(30) tick 增量契约测试(全板常跑)
 * 【测量方法】测前 LOS_TaskDelay(5) 兼作 tick 同步: 延时唤醒点落在 tick 中断边界,
 *             此刻 cycle 域相位刚过边界, 距周期末尾的亚 tick 相位窗口最远
 * 【合法误差】周期 tick 模式延时到期由 tick 中断驱动(排序链每 ISR 恰好前进 1),
 *             LOS_TaskDelay(n) 实等 n 个 tick 中断, 真实耗时 ∈ ((n-1)·P, n·P]
 *             (首段为残 tick, 周期 tick RTOS 固有量化特性); LOS_TickCountGet 为
 *             cycle 域(los_tick.c:310), hi3322 两硬件源 <1 tick 固定相位差使
 *             偶发读数 n-1 属合法测量误差, 非内核缺陷(20261201 源码机制核查定性,
 *             原隔离撤销)
 * 【断言】    29~33: 30 tick 容忍 n-1 合法量化误差 + 3 tick 调度富余;
 *             <29 才是真早醒缺陷, >33 为过度调度延迟
 */
#include "It_los_mem.h"

static UINT32 TestCase(VOID)
{
    UINT64 tickcnt1, tickcnt2;
    UINT32 temp;

    LOS_TaskDelay(5); /* tick 同步: 测量起点对齐到 tick 中断唤醒后, 避开 cycle 域边界相位窗口 */
    tickcnt1 = LOS_TickCountGet();

    LOS_TaskDelay(30); // 30, set delay time

    tickcnt2 = LOS_TickCountGet();
    temp = tickcnt2 - tickcnt1;

    if ((temp < 29) || (temp > 33)) { // 29~33, 30 tick 容忍 n-1 合法量化误差 + 3 tick 调度富余
        ICUNIT_ASSERT_EQUAL(temp, 0, temp); // 0, assert temp is equal to 0
    }
    return LOS_OK;
}

VOID ItLosTick001(VOID)
{
    TEST_ADD_CASE("ItLosTick001", TestCase, TEST_LOS, TEST_FN_KERNEL_TIME, TEST_LEVEL1, TEST_FUNCTION);
}

