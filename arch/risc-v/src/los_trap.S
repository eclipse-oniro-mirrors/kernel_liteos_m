/*
 * Copyright (c) 2013-2020, Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Description: RISC-V default trap (interrupt) entry — HalTrapVector. Uses
 *              stack_ops.h macros but keeps OHOS symbols and the
 *              interrupt-dispatch model. LinxCore131 overrides it via
 *              src/linx131/trap.S (file replacement in BUILD.gn).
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

#ifndef _LOS_TRAP_S
#define _LOS_TRAP_S
#include "arch/stack_ops.h"

.section .interrupt.HalTrapVector.text, "ax"
.extern HalTrapEntry
.extern HalHwiInterruptDone
.extern OsSchedProcSchedFlag
.extern OsExcHwiLose
#ifdef LOSCFG_KERNEL_PERF
.extern OsPerfSetIrqRegs
#endif
.global HalTrapVector
.global TrapVector
.set    TrapVector, HalTrapVector
.align 6

HalTrapVector:
    PUSH_CALLER_REG
#ifdef LOSCFG_KERNEL_PERF
    csrr    a0, MEPC
    mv      a1, s0
    call    OsPerfSetIrqRegs
#endif
    csrr  a0, mcause
    li    a1, MCAUSE_MASK_INT_BIT
    li    a2, MCAUSE_MASK_INT_NUM
    and   a1, a0, a1            /* a1 = interrupt bit */
    and   a0, a2, a0            /* a0 = interrupt number */
    beqz  a1, HalTrapEntry      /* not an interrupt → exception */
#ifdef LOSCFG_ARCH_LINX_M
    csrr  t0, MCAUSE
    sw    t0, 0 * REGBYTES(sp)  /* slot 0 = mcause */
    csrr  t0, mepc
    sw    t0, 1 * REGBYTES(sp)  /* slot 1 = mepc */
#else
    csrr  t0, mstatus
    sw    t0, 0 * REGBYTES(sp)  /* slot 0 = mstatus */
    csrr  t0, mepc
    sw    t0, 1 * REGBYTES(sp)  /* slot 1 = mepc */
#endif

#if defined(LOSCFG_ARCH_LINX_M) && defined(LOSCFG_ARCH_INTERRUPT_PREEMPTION)
FirstInterruptHandle:
    csrrci a0, MNXTI, LOS_MSTATUS_MIE /* Get highest current interrupt and disable interrupts. */
    beqz   a0, InterruptLose
    INTERRUPT_STACK_SWAP t0, t1       /* conditionally swap the stack pointer. */
ServiceLoop:
    lw     a1, (a0)
    jalr   a1                         /* Call C ABI Routine */
    csrrci a0, MNXTI, LOS_MSTATUS_MIE
    bnez   a0, ServiceLoop            /* OsIntHandle will enable and then disable interrupts */
InterruptRestore:
    la     a0, __irq_stack_top
    bne    a0, sp, NoSwitch
InterruptPost:
    csrrw  sp, MSCRATCH, sp
    lw     t0, 0 * REGBYTES(sp)
    csrw   MCAUSE, t0
#else
    csrw  MSCRATCH, sp
    la    sp, __irq_stack_top
    jal   HalHwiInterruptDone
    csrr  sp, MSCRATCH
#endif

TaskSwitch:
    call  OsSchedProcSchedFlag

NoSwitch:
#ifdef LOSCFG_ARCH_RISCV_TES
    /* TES: re-arm trusted execution before return (tmeseps.PTES). */
    li    t0, TMESEPS_PTES_MASK
    csrs  tmeseps, t0
#endif

    lw    t0, 1 * REGBYTES(sp)
    csrw  mepc, t0
#ifdef LOSCFG_ARCH_LINX_M
    lw    t0, 0 * REGBYTES(sp)
    csrw  MCAUSE, t0            /* write back the entry mcause */
#else
    lw    t0, 0 * REGBYTES(sp)
    csrw  mstatus, t0
#endif
    POP_CALLER_REG
    mret

#if defined(LOSCFG_ARCH_LINX_M) && defined(LOSCFG_ARCH_INTERRUPT_PREEMPTION)
InterruptLose:
    lw     a1, 1 * REGBYTES(sp)
    lw     a0, 0 * REGBYTES(sp)
    call   OsExcHwiLose
    j      NoSwitch
#endif
#endif /* _LOS_TRAP_S */
