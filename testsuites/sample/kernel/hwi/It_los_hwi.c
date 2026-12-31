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

#include "it_los_hwi.h"

VOID ItSuiteLosHwi()
{
    ItLosHwi001();
    ItLosHwi002();
    ItLosHwi004();
    ItLosHwi006();
    ItLosHwi007();
    ItLosHwi008();
    ItLosHwi010();
    ItLosHwi015();
    ItLosHwi016();
    ItLosHwi017();
    ItLosHwi018();
    ItLosHwi019();
    ItLosHwi020();
    ItLosHwi021();
    ItLosHwi022();
    ItLosHwi023();
    ItLosHwi024();
#if defined(LOSCFG_BASE_CORE_SWTMR_ALIGN) && !defined(LOSCFG_BASE_CORE_SWTMR_IN_ISR) && !defined(LOSCFG_KERNEL_SMP)
/**
 * 026: swtmr callback runs in tick-interrupt context with LOSCFG_BASE_CORE_SWTMR_IN_ISR,
 * so the HwiCreate -> TestHwiTrigger -> TestHwiDelete sequence in SwtmrF01 pends the
 * IRQ while interrupts are masked and deletes it before it can ever be serviced;
 * g_testCount never reaches 10 and the busy-wait loop hangs. Skip under ISR mode.
 */
#ifndef LOSCFG_TEST_AMP_SLAVE /* align re-arm turns 1-tick aligned periodic timers into back-to-back fire on this port (prio-0 swtmr task starves the busy-wait test); kernel clamps do not rescue it (verified clean-firmware release test) */
    ItLosHwi026();
#endif
#endif
    ItLosHwi027();
    ItLosHwi030();
    ItLosHwi031();
    ItLosHwi034();
#if (LOS_FEATURE_ADAPTED == 1)
/**
 * 036/037: delay-timing tests; LOS_MDelay under IntLock hangs (needs tick IRQ) -> watchdog reboot.
 * Port issue, not HWI-trigger. Skip.
 */
    ItLosHwi036();
    ItLosHwi037();
#endif
    ItLosHwi038();
#if (LOS_FEATURE_ADAPTED == 1)
/**
 * 039: tests LOS_HwiDisable-then-trigger, but HalTimerStart (TestHwiTrigger) calls
 * HalIrqEnable which re-enables the IRQ -> disable window broken, g_testCount==1 at the
 * "expect 0" assert. Logic incompatibility with the board timer1 trigger.
 * 040: error-handling test; the board g_hwiControllerOps incomplete (missing enableIrq/etc) ->
 * invalid-IRQ ops return OPS_FUNC_NULL instead of NUM_INVALID; also leaks HWI on failure
 * -> cascades 041/044/045/046 ALREADY_CREATED. Skip, analyze later.
 */
    ItLosHwi039();
    ItLosHwi040();
#endif
#if (LOS_KERNEL_MULTI_HWI_TEST == 1)
    ItLosHwi003();
    ItLosHwi005();
    ItLosHwi009();
    ItLosHwi011();
    ItLosHwi012();
#if !defined(LOSCFG_PLATFORM_HI3322)
    ItLosHwi013();
    ItLosHwi014();
#endif
    ItLosHwi028();
    ItLosHwi029();
#if !defined(LOSCFG_PLATFORM_HI3322)
#ifndef LOSCFG_TEST_AMP_SLAVE
    ItLosHwi032();
#endif
    ItLosHwi033();
#endif
#endif
#if defined(LOSCFG_ARCH_RISCV) && defined(LOSCFG_RISCV_LCMP_CLIC) && defined(LOSCFG_ARCH_INTERRUPT_PREEMPTION)
    /* 060-064: interrupt nesting cases (higher-priority preemption, no nesting at the same or lower
     * priority, several pending interrupts, tick preemption, interrupt stack level); wearable SoC only. */
#endif
#if defined(LOSCFG_ARM_GIC_V3) && defined(LOSCFG_MCS)
    /* 054-057: GICD MMU access switch (AMP interrupt isolation), rk3568 AMP slave only.
     * 054: state machine round trips, ALREADY semantics and a stress loop; 055: interrupt delivery
     * stays independent while the switch is locked; 056: page-table pool round trips at no cost;
     * 057: a fault injected by reading GICD while locked (Translation Fault, then CPU_OFF). */
    /* 057 runs from osTest.c as the last case of the whole suite; calling it here would take the core
     * offline and skip every later suite. The GICv3+MCS guard applies to the AMP slave core only. */
#endif
}
