/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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
 * "AS IS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
 * USE OR OTHER DEALINGS IN THE SOFTWARE.
 * ----------------------------------------------------------------------------
 */

#ifndef _LOS_TRAP_BOX_S
#define _LOS_TRAP_BOX_S

#ifdef LOSCFG_BOX

#include "arch/stack_ops.h"
#include "los_box_dispatch.h"

.section .interrupt.HalTrapVector.text, "ax"
.extern HalTrapEntry
.extern HalHwiInterruptDone
.extern OsSchedProcSchedFlag
.extern HandleSyscall
.extern g_sysMode
.global HalTrapVector
.align 6

/* tp = 1 when the interrupted context runs in U-mode (g_sysMode), 0 otherwise. */
.macro GET_ORIGIN tpReg
    GET_SYMBOL_ADDR_WITHOUT_RELAX \tpReg, g_sysMode
    LREG    \tpReg, 0(\tpReg)
.endm

HalTrapVector:
    /* Extract the exception code without touching mscratch: every interrupt
     * parks its frame sp there (csrw MSCRATCH, sp below) until after
     * HalHwiInterruptDone, and a PRINTK inside an ISR takes the ecall path
     * through here, so an ecall must not clobber it. With
     * LOSCFG_ARCH_LINX_M the code fits in bits 0..11 (MCAUSE_CODE_MASK 0xFFF),
     * so shifts replace the mask register. t0 is parked in mscratch only on
     * the non-ecall paths, where the U-origin stack switch below needs it. */
    csrr    tp, MCAUSE
    slli    tp, tp, 20
    srli    tp, tp, 20                         /* tp = mcause & 0xFFF */
    addi    tp, tp, -MCAUSE_ECALL_U
    beqz    tp, HandleSyscall
    addi    tp, tp, MCAUSE_ECALL_U - MCAUSE_ECALL_M
    beqz    tp, HandleSyscall

    /* Non-ecall trap: park t0 for the U-origin stack switch below. */
    csrw    MSCRATCH, t0

    GET_ORIGIN tp
    beqz    tp, 1f                            /* kernel origin: frame below sp */

    /* user origin: publish the user sp, continue on the kernel stack */
    GET_SYMBOL_ADDR_WITHOUT_RELAX t0, g_newTask
    LREG    t0, 0(t0)
    sw      sp, TASK_CB_USER_SP(t0)
    lw      sp, TASK_CB_KERNEL_SP(t0)
    csrr    t0, MSCRATCH                      /* the user's t0 again */

1:
    PUSH_CALLER_REG

    /* a0 = interrupt number (HalHwiInterruptDone argument), a1 = interrupt bit */
    csrr    a0, MCAUSE
    li      a1, MCAUSE_MASK_INT_BIT
    li      a2, MCAUSE_MASK_INT_NUM
    and     a1, a0, a1
    and     a0, a2, a0
    csrr    t0, MSTATUS
    SREG    t0, 0 * REGBYTES(sp)               /* slot 0 = mstatus */
    csrr    t0, MEPC
    SREG    t0, 1 * REGBYTES(sp)               /* slot 1 = mepc */
    csrr    t0, MCAUSE
    SREG    t0, 2 * REGBYTES(sp)               /* slot 2 = mcause (resume state) */
    SREG    tp, 3 * REGBYTES(sp)               /* slot 3 = origin (1 = U) */

    /* from here on the kernel runs on behalf of a kernel context */
    SWITCH_SYSMODE_TO_KERNEL t0

    beqz    a1, HalTrapEntry                   /* exception -> generic handler */

    /* a0 = interrupt number (HalHwiInterruptDone argument), a1 = interrupt bit */
    csrr    a0, MCAUSE
    li      a1, MCAUSE_MASK_INT_BIT
    and     a1, a0, a1
    li      a2, MCAUSE_MASK_INT_NUM
    and     a0, a2, a0

    csrw    MSCRATCH, sp
    la      sp, __irq_stack_top
    jal     HalHwiInterruptDone
    csrr    sp, MSCRATCH

    /* OsSchedProcSchedFlag is VOID in this kernel and preempts itself
     * (OsPreemptable + INT_PEND_RESCH -> OsSchedPreempt -> OsSchedResched ->
     * ArchTaskSchedule): the switch to the next task happens inside this
     * call, and when the interrupted task is scheduled again the C chain
     * returns here and the return path below completes the trap (as in
     * src/los_trap.S). Do not branch on a0: it is garbage after the VOID call. */
    call    OsSchedProcSchedFlag

    lw      tp, 3 * REGBYTES(sp)               /* tp = origin (0/1), survives POP_CALLER_REG */
    lw      t0, 1 * REGBYTES(sp)
    csrw    MEPC, t0
    /* mcause carries the interrupted context's resume state and is written
     * back before mret. The MPP bits are sticky (the hardware does not
     * rewrite them per trap), so the saved slot 2 value is forced to the
     * interrupted context's own mode (slot 3); a stale U value would resume
     * kernel code in U-mode. */
    lw      t0, 2 * REGBYTES(sp)
    csrw    MCAUSE, t0
    beqz    tp, 4f                             /* kernel origin: MPP = M */
    li      t0, LOS_MCAUSE_MPP
    csrrc   zero, MCAUSE, t0                   /* U origin: clear the MPP bits */
    li      t0, LOS_MCAUSE_MPIE
    csrs    MCAUSE, t0                         /* MPIE = 1: mret re-enables MIE */
    j       5f
4:
    li      t0, LOS_MCAUSE_M
    csrs    MCAUSE, t0                         /* MPP = M | MPIE */
5:
    GET_SYMBOL_ADDR_WITHOUT_RELAX t1, g_sysMode
    sw      tp, 0(t1)                          /* g_sysMode = origin */

    /* No mstatus write on this return path: with LOSCFG_ARCH_LINX_M the mret
     * privilege comes from mcause[29:28], which the code above already forces
     * to the origin's mode, and an mstatus write-back here turned mstatus.FS
     * off (every FPU instruction then trapped as illegal). A standard core
     * sets MPP = U at the trap itself, so nothing needs to be forced here. */
    POP_CALLER_REG
    beqz    tp, 2f                              /* kernel origin: keep the kernel sp */
    /* U-origin return. sp is back at the trap entry position (POP_CALLER_REG
     * released the frame): re-publish TASK_CB_KERNEL_SP, which a preempting
     * switch inside the handler rewrote with the deep switch position (same
     * bookkeeping as the syscall epilogue; without it the entry position
     * crawls toward the stack base). t0 carries the interrupted context's
     * value again and must survive this interrupt return: park it in MSCRATCH
     * and restore it after the sp switch. */
    csrrw   t0, MSCRATCH, t0                   /* park the user's t0, take scratch */
    GET_SYMBOL_ADDR_WITHOUT_RELAX t0, g_newTask
    LREG    t0, 0(t0)
    sw      sp, TASK_CB_KERNEL_SP(t0)          /* entry position again */
    LREG    sp, TASK_CB_USER_SP(t0)            /* back on the user stack */
    csrrw   t0, MSCRATCH, t0                   /* the user's t0 back */
2:
    mret

#endif /* LOSCFG_BOX */
#endif /* _LOS_TRAP_BOX_S */
