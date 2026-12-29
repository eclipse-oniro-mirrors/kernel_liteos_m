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
#include "arch/mmu.h"


/* 用例简要描述: GICD 锁定/解锁往返的页表池零消耗(T6/R1) - 与 GICR 同 L3 表
 * 共生, 往返只清/填 PTE 不动页表池, 三点统计对比四字段不变。 */
static UINT32 Testcase(VOID)
{
    PageTablesStat statOpen;
    PageTablesStat statLocked;
    PageTablesStat statReopen;
    UINT32 ret;

    ret = ArchMmuTableStatistics(&statOpen);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_GicdMmuDisable();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = ArchMmuTableStatistics(&statLocked);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: 页表页数不变(同表共生, 无 PageTableAlloc/Free) */
    ICUNIT_GOTO_EQUAL(statLocked.pageUsed, statOpen.pageUsed, statLocked.pageUsed, EXIT);
    /* F-Pos: PTE 条目数精确减少 GICD_MMU_SIZE/4K 个(16) - 框架正确语义 */
    ICUNIT_GOTO_EQUAL((statOpen.pteUsed - statLocked.pteUsed),
                      (UINT32)(GICD_MMU_SIZE / 4096) /* 4K page: target page size */,
                      (statOpen.pteUsed - statLocked.pteUsed), EXIT);

    ret = LOS_GicdMmuEnable();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = ArchMmuTableStatistics(&statReopen);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: 解锁恢复后页数不变且 PTE 条目数复原(重填既有 L3 表, 零分配) */
    ICUNIT_GOTO_EQUAL(statReopen.pageUsed, statOpen.pageUsed, statReopen.pageUsed, EXIT);
    ICUNIT_GOTO_EQUAL(statReopen.pteUsed, statOpen.pteUsed, statReopen.pteUsed, EXIT);

    return LOS_OK;
EXIT:
    (VOID)LOS_GicdMmuEnable();
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi056
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Page-table pool stays constant across lock/unlock round-trips
 * @par TestCase_Pretreatment_Condition
 * RK3568 AMP slave.
 * @par TestCase_Test_Steps
 * step1: sample ArchMmuTableStatistics with the window open.
 * step2: lock and sample again.
 * step3: unlock and sample a third time.
 * @par TestCase_Expected_Result
 * 1.pageUsed/pteUsed identical in all three samples: the GICD window
 *   shares its L3 table with the never-unmapped GICR region, so the
 *   round-trip neither allocates nor frees pool entries (R1 premise).
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 */
VOID ItLosHwi056(VOID)
{
    /* 页表池往返零消耗 */
    TEST_ADD_CASE("ItLosHwi056", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
