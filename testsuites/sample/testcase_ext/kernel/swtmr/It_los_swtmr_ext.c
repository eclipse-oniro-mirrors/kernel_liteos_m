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
 * Extension test cases split from It_los_swtmr.c: ItSuiteLosSwtmr() calls only cases that are not part of the
 * LINUX baseline. osTest.c reaches it through the extension entry points when LOSCFG_TEST_SUITE_EXTENSION is set.
 */
#include "It_los_swtmr.h"

VOID ItSuiteLosSwtmrExt(void)
{
#if defined(LOSCFG_KERNEL_CPUP) && !defined(LOSCFG_OBSOLETE_API)
    OsCpupStop();
#endif
    ItLosSwtmrApi001();
    ItLosSwtmrApi002();
#ifdef LOSCFG_BASE_CORE_SWTMR_ALIGN
    ItLosSwtmrApi003();
    ItLosSwtmrApi004();
#endif
#if (LOS_KERNEL_TEST_FULL == 1)
#ifdef LOSCFG_BASE_CORE_SWTMR_ALIGN
    ItLosSwtmrAlign032();
#endif
#if (LOS_KERNEL_HWI_TEST == 1)
    ItLosSwtmr121();
    ItLosSwtmr122();
    ItLosSwtmr123(); /* 超长周期 rollnum 钳位分支 */
#endif
#endif
#if !defined(LOSCFG_BASE_CORE_SWTMR_IN_ISR)
#if defined(KERNEL_BUG_23_SWTMR_EXPIRYLIST_LEAK) && KERNEL_BUG_23_SWTMR_EXPIRYLIST_LEAK == 1
    ItLosSwtmr124();
#endif
#endif
#if defined(LOSCFG_KERNEL_CPUP) && !defined(LOSCFG_OBSOLETE_API)
    OsCpupStart();
#endif
}
