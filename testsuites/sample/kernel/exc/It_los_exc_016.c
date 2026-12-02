/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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

#include "it_los_exc.h"
#include "los_exc.h"
#include "los_arch_interrupt.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

#ifdef LOSCFG_PLATFORM_EXC

/* Non-destructive: calls OsExcInfoDisplay directly with a synthetic context, no
 * real CPU exception. HalExcEntry routes every un-hooked exception through this
 * function, so it must return cleanly and fill g_excInfo for both exception
 * and NMI causes. */
static UINT32 Testcase(VOID)
{
    LosExcInfo origInfo = g_excInfo;
    static LosExcContext ctx;
    UINT32 ret;

    (VOID)memset_s(&ctx, sizeof(ctx), 0, sizeof(ctx));

    /* 1. exception cause (interrupt bit clear): type is the exception code */
    ctx.mcause = 2U; /* illegal instruction */
    ctx.mtval = 0x12345678;
    OsExcInfoDisplay(ctx.mcause, &ctx);

    ICUNIT_GOTO_EQUAL(g_excInfo.type, (UINT16)ctx.mcause, g_excInfo.type, EXIT);
    ICUNIT_GOTO_EQUAL(g_excInfo.context, &ctx, (UINT32)(UINTPTR)g_excInfo.context, EXIT);
    if (!LOS_TaskIsScheduled()) {
        ICUNIT_GOTO_EQUAL(g_excInfo.thrID, OS_NULL_INT, g_excInfo.thrID, EXIT);
    }

    /* 2. NMI cause (interrupt bit set): must not be looked up in the exception
     *    table; the low bits (12) collide with "Instruction page fault". */
    ctx.mcause = TRAP_INTERRUPT_MODE_MASK | NUM_HAL_INTERRUPT_NMI;
    OsExcInfoDisplay(ctx.mcause, &ctx);
    ICUNIT_GOTO_EQUAL(g_excInfo.type, (UINT16)(ctx.mcause & 0x1FF), g_excInfo.type, EXIT);
    ICUNIT_GOTO_EQUAL(g_excInfo.context, &ctx, (UINT32)(UINTPTR)g_excInfo.context, EXIT);

    /* 3. NULL context is rejected without touching g_excInfo */
    g_excInfo.type = 0x5A5A;
    OsExcInfoDisplay(ctx.mcause, NULL);
    ICUNIT_GOTO_EQUAL(g_excInfo.type, 0x5A5A, g_excInfo.type, EXIT);

    ret = LOS_OK;
EXIT:
    g_excInfo = origInfo;
    return ret;
}

VOID ItLosExc016(VOID)
{
    TEST_ADD_CASE("ItLosExc016", Testcase, TEST_LOS, TEST_FN_KERNEL_EXC, TEST_LEVEL0, TEST_FUNCTION);
}

#endif /* LOSCFG_PLATFORM_EXC */

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
