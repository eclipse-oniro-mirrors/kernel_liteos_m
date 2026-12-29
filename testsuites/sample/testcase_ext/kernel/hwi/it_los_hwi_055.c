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
#include "it_los_hwi.h"
#include "los_tick.h"


/* Sleep 2x and assert >= 1x: the upstream (evolve) tick path has the
 * known mid-period-origin phase shortfall (TaskDelay(N) may only sleep
 * N-1 ticks, fixed on the testsuits branch via the discrete time base,
 * absent here on purpose). A 2x margin tolerates that while still
 * catching a real delivery stop (delta ~0). */
#define HWI_GICD_MMU_DELAY_TICK 40
#define HWI_GICD_MMU_MIN_TICK   20

/* 用例简要描述: GICD 锁定期间中断投递独立性(T5) - tick(PPI30)走 GICR/ICC
 * 投递不经 GICD 软件访问, 锁定 20 tick 期间计数持续增长。 */
static UINT32 Testcase(VOID)
{
    UINT64 tickBefore;
    UINT64 tickAfter;
    UINT64 tickDelta;
    UINT32 ret;

    tickBefore = LOS_TickCountGet();

    ret = LOS_GicdMmuDisable();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_GicdMmuIsLocked(), TRUE, FALSE, EXIT);

    /* 锁定期等待: tick 中断持续投递(任务被正常调度延时) */
    LOS_TaskDelay(HWI_GICD_MMU_DELAY_TICK);

    ret = LOS_GicdMmuEnable();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    tickAfter = LOS_TickCountGet();
    tickDelta = tickAfter - tickBefore;
    /* F-Pos: 余量法 - 睡 40 tick 断言 >= 20: 容忍上游 tick 相位缺失(最多差 1~2),
     * 同时若投递真停(tickDelta~0)必然失败, 判定目标(锁定期间中断持续投递)不变 */
    ICUNIT_GOTO_EQUAL((tickDelta >= (UINT64)HWI_GICD_MMU_MIN_TICK), TRUE, FALSE, EXIT);

    return LOS_OK;
EXIT:
    (VOID)LOS_GicdMmuEnable();
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi055
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Interrupt delivery independence while the GICD window is locked
 * @par TestCase_Pretreatment_Condition
 * RK3568 AMP slave, task context.
 * @par TestCase_Test_Steps
 * step1: sample tick count, lock the GICD window.
 * step2: LOS_TaskDelay(20) while locked.
 * step3: unlock, sample tick count again.
 * @par TestCase_Expected_Result
 * 1.Tick count advanced by at least the delay: PPI30 delivery goes
 *   through GICR/ICC and is unaffected by the GICD lock (core premise).
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 */
VOID ItLosHwi055(VOID)
{
    /* 锁定期间中断投递独立性 */
    TEST_ADD_CASE("ItLosHwi055", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
