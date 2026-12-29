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


/* 用例简要描述: 锁定态 GICD 访问 fault 注入(T2/A1 板级专项)。
 * 必须为测试序列最后一个用例: 注入的 Translation Fault 经 GICD-locked
 * 分类器打印专属提示后走既有异常流程, AMP slave 按 ExcSlavePoweroff
 * 自陷 CPU_OFF, 测试框架随之终止(设计行为)。通过证据 = 串口出现
 * "GICD access blocked" 提示 + 异常 dump, 不以 iCunit 计数回报。 */
static UINT32 Testcase(VOID)
{
    volatile UINT32 *gicdCtl = (volatile UINT32 *)(UINTPTR)GICD_BASE;
    UINT32 ret;
    UINT32 val;

    ret = LOS_GicdMmuDisable();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(LOS_GicdMmuIsLocked(), TRUE, FALSE, EXIT);

    /* fault 注入: 锁定态读 GICD_CTLR -> Translation Fault(ESR.EC=0x25)
     * -> los_fault.c GICD 分类器专属提示 -> 异常 dump -> CPU_OFF。 */
    val = *gicdCtl;
    (VOID)val; /* 不可达: fault 不返回 */

    return LOS_OK; /* 不可达 */
EXIT:
    (VOID)LOS_GicdMmuEnable();
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_IRQ
 * @par TestCase_Number
 * ItLosHwi057
 * @par TestCase_TestCase_Type
 * Function test (fault injection, sequence-terminal)
 * @brief Inject a GICD read while the window is locked (T2/A1 proof)
 * @par TestCase_Pretreatment_Condition
 * RK3568 AMP slave; MUST be the last case of the whole suite.
 * @par TestCase_Test_Steps
 * step1: lock the window (Disable, assert IsLocked).
 * step2: read GICD_CTLR -> hardware Translation Fault.
 * step3: (serial) GICD-locked classifier hint + exception dump + CPU_OFF.
 * @par TestCase_Expected_Result
 * 1.Serial shows "GICD access blocked: FAR=... locked by
 *   LOS_GicdMmuDisable()" before the generic exception dump.
 * 2.Slave powers itself off (ExcSlavePoweroff); framework terminates.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * false (evidence is serial output, not iCunit accounting)
 */
VOID ItLosHwi057(VOID)
{
    TEST_ADD_CASE("ItLosHwi057", Testcase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL1, TEST_FUNCTION);
}
