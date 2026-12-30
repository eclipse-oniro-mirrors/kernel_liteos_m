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

#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

UINT32 g_traceSem[TRACE_SCN_SEM_SLOT];
UINT32 g_traceMux;
UINT32 g_traceQueue;
EVENT_CB_S g_traceEvent;
volatile UINT32 g_traceFlag[TRACE_SCN_FLAG_SLOT];
volatile UINT32 g_traceRec[TRACE_SCN_REC_SLOT];
UINT8 g_tracePool[TRACE_SCN_POOL_SIZE] __attribute__((aligned(8)));

VOID ItSuiteLosTrace(VOID)
{
#if defined(LOSCFG_KERNEL_TRACE) && defined(LOSCFG_KERNEL_INITCALL) && (LOSCFG_KERNEL_INITCALL == 1)

    ItLosTrace001();
    ItLosTrace002();
    ItLosTrace003();
    ItLosTrace005();
    ItLosTrace006();
    ItLosTrace004();
    ItLosTrace007();
    ItLosTrace009();
    ItLosTrace011();
    ItLosTrace012();
    ItLosTrace013();
    ItLosTrace014();
    ItLosTrace015();
    ItLosTrace016();
    ItLosTrace017();
    ItLosTrace018();
    ItLosTrace019();
    ItLosTrace020();
    ItLosTrace021();
    ItLosTrace022();
    ItLosTrace023();
    ItLosTrace024();
    ItLosTrace025();
    ItLosTrace026();
    ItLosTrace027();
    ItLosTrace028();
    ItLosTrace029();
    ItLosTrace030();
    ItLosTrace031();
    ItLosTrace032();
    ItLosTrace033();
    ItLosTrace034();
    ItLosTrace035();
    ItLosTrace036();
    ItLosTrace037();
    ItLosTrace038();
    ItLosTrace044();
    ItLosTrace046();
    ItLosTrace048();
    ItLosTrace050();
    ItLosTrace051();
    ItLosTrace052();
    ItLosTrace054();
    ItLosTrace055();
    ItLosTrace056();
    ItLosTrace057();
    ItLosTrace059();
    ItLosTrace060();
    ItLosTrace061();
    ItLosTrace062();
    ItLosTrace063();
    ItLosTrace064();
    ItLosTrace067();
    ItLosTrace068();
    ItLosTrace069();
    ItLosTrace070();
    ItLosTrace071();
    ItLosTrace072();
    ItLosTrace073();
    ItLosTrace074();
    ItLosTrace075();
    ItLosTrace076();
    ItLosTrace077();
    ItLosTrace078();
    ItLosTrace079();

    /* Isolated: a normal case that must be enabled manually to verify. */
    TEST_CASE_ISOLATE(ItLosTrace047());

#if !defined(TEST_HWI_TRIG_NO_SOFTTRIG)
    ItLosTrace043();
    ItLosTrace058();
    ItLosTrace065();
    ItLosTrace066();
#if (LOS_KERNEL_MULTI_HWI_TEST == 1)
    ItLosTrace041();
#endif
    ItLosTrace039();
    ItLosTrace040();
#endif /* !TEST_HWI_TRIG_NO_SOFTTRIG */

#if !defined(CHIP_HI3322) && !defined(CHIP_WS63) && !defined(TEST_HWI_TRIG_NO_SOFTTRIG)
    /* 042: interrupt-injection chain plus the zero-noise tick frame contract. */
    ItLosTrace042();
#elif defined(CHIP_HI3322) || defined(CHIP_WS63)
    /* Isolated: a normal case that must be enabled manually to verify. */
    TEST_CASE_ISOLATE(ItLosTrace042());
#endif

#if !defined(CHIP_HI3322) && !defined(CHIP_WS63) && !defined(TEST_HWI_TRIG_NO_SOFTTRIG)
    /* 045: injection-chain contract for the soft-trigger window. */
    ItLosTrace045();
#elif defined(CHIP_HI3322) || defined(CHIP_WS63)
    /* Isolated: a normal case that must be enabled manually to verify. */
    TEST_CASE_ISOLATE(ItLosTrace045());
#endif

#if !defined(CHIP_HI3322) && !defined(CHIP_WS63)
    /* Board-window group (emulators): 008/010/049/053 window narrative contract; the physical
     * boards keep them isolated below. */
    ItLosTrace008();
    ItLosTrace010();
    ItLosTrace049();
    ItLosTrace053();
#endif
#if defined(CHIP_HI3322) || defined(CHIP_WS63)
    /* Isolated: normal cases that must be enabled manually to verify. */
    TEST_CASE_ISOLATE(ItLosTrace008());
    TEST_CASE_ISOLATE(ItLosTrace010());
    TEST_CASE_ISOLATE(ItLosTrace049());
    TEST_CASE_ISOLATE(ItLosTrace053());
#endif

#endif
}
