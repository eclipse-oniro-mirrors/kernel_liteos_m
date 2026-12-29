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
/*
 * Extension test cases split from It_los_hwi.c: ItSuiteLosHwi() calls only cases that are not part of the
 * LINUX baseline. osTest.c reaches it through the extension entry points when LOSCFG_TEST_SUITE_EXTENSION is set.
 */
#include "it_los_hwi.h"

VOID ItSuiteLosHwiExt(VOID)
{
#ifdef LOSCFG_IRQ_RESP_COUNT
    ItLosHwi041();
#endif
#ifdef LOSCFG_HWI_BOTTOM_HALF
    ItLosHwi042();
    ItLosHwi048();
#endif
#ifdef LOSCFG_HWI_PRE_POST_PROCESS
    ItLosHwi044();
#endif
#ifdef LOSCFG_HWI_WITH_ARG
    ItLosHwi045();
#endif
    ItLosHwi046();
    ItLosHwi047();
    ItLosHwi049();
    ItLosHwi050();
    ItLosHwi051();
#if defined(LOSCFG_ARCH_ARM) && defined(LOSCFG_CORTEX_M_NVIC)
    ItLosHwi052();
#if defined(LOSCFG_HWI_ENABLE_ON_CREATE)
    ItLosHwi059();
#endif
#endif
#if defined(LOSCFG_ARCH_RISCV) && defined(LOSCFG_RISCV_HIMIDEERV200_PLIC)
    ItLosHwi053();
#endif
    ItLosHwi058();
#if defined(LOSCFG_ARCH_RISCV) && defined(LOSCFG_RISCV_LCMP_CLIC) && defined(LOSCFG_ARCH_INTERRUPT_PREEMPTION)
    ItLosHwi060();
    ItLosHwi061();
    ItLosHwi064();
#ifdef LOSCFG_HWI_PRE_POST_PROCESS
    ItLosHwi062();
#endif
#ifdef LOSCFG_PLATFORM_HI3322
    ItLosHwi063();
#endif
#endif
#if defined(LOSCFG_ARM_GIC_V3) && defined(LOSCFG_MCS)
    ItLosHwi054();
    ItLosHwi055();
    ItLosHwi056();
#endif
}
