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


/* 循环次数: 自动化用例内取 100 控制时长(全量套件场景);
 * 1000 次压力循环为上板专项(T6 全量口径)。 */
#define HWI_GICD_MMU_LOOP 100

/* 用例简要描述: GICD MMU 开关状态机往返/ALREADY 严格语义/压力循环(T3/T4/T6/D6) */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;

    /* F-Pos: 启动默认开放(D2) */
    ICUNIT_GOTO_EQUAL(LOS_GicdMmuIsLocked(), FALSE, TRUE, EXIT);

    /* F-Pos: 上锁/解锁往返 + 状态镜像翻转(T4) */
    ret = LOS_GicdMmuDisable();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_GicdMmuIsLocked(), TRUE, FALSE, EXIT);
    ret = LOS_GicdMmuEnable();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_GicdMmuIsLocked(), FALSE, TRUE, EXIT);

    /* F-Pos/F-Inv: ALREADY 严格语义(D6): 重复调用返回 ALREADY 码且状态不变,
     * 状态认知偏差必须暴露(以为锁着实际开着 = 防护失效无人知晓) */
    ret = LOS_GicdMmuEnable();
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_HWI_GICD_ALREADY_OPEN, ret, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_GicdMmuIsLocked(), FALSE, TRUE, EXIT);
    ret = LOS_GicdMmuDisable();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_GicdMmuDisable();
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_HWI_GICD_ALREADY_LOCKED, ret, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_GicdMmuIsLocked(), TRUE, FALSE, EXIT);
    ret = LOS_GicdMmuEnable();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Loop: 压力往返(T6 缩配), 每轮校验状态翻转与返回值 */
    for (i = 0; i < HWI_GICD_MMU_LOOP; i++) {
        ret = LOS_GicdMmuDisable();
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ICUNIT_GOTO_EQUAL(LOS_GicdMmuIsLocked(), TRUE, FALSE, EXIT);
        ret = LOS_GicdMmuEnable();
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ICUNIT_GOTO_EQUAL(LOS_GicdMmuIsLocked(), FALSE, TRUE, EXIT);
    }

    return LOS_OK;
EXIT:
    (VOID)LOS_GicdMmuEnable(); /* 现场恢复: 终态保持开放 */
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi054
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test LOS_GicdMmuDisable/Enable/IsLocked state round-trip and idempotency
 * @par TestCase_Pretreatment_Condition
 * RK3568 AMP slave (aarch64 GICv3 + MCS), GICD-quiet time.
 * @par TestCase_Test_Steps
 * step1: assert default open; disable->locked, enable->open.
 * step2: repeated disable/enable return the ALREADY error codes
        (LOS_ERRNO_HWI_GICD_ALREADY_LOCKED/_OPEN) with state unchanged.
 * step3: 100 lock/unlock cycles, verify return and mirror each round.
 * @par TestCase_Expected_Result
 * 1.All calls return LOS_OK; IsLocked mirrors the page-table state.
 * 2.No page-table pool growth (see ItLosHwi056).
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 */
VOID ItLosHwi054(VOID)
{
    /* 状态机往返/幂等/压力循环 */
    TEST_ADD_CASE("ItLosHwi054", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
