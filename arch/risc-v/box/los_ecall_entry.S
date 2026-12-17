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
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR ANY PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef _LOS_ECALL_ENTRY_S
#define _LOS_ECALL_ENTRY_S

#ifdef LOSCFG_BOX

#include "arch/stack_ops.h"
#include "los_box_dispatch.h"

.global  HandleSyscall
.global  OsSyscallEpilogue
.extern  OsExcSyscall
.extern  g_newTask
.extern  g_sysMode

.section .interrupt.text, "ax"
.align   2
HandleSyscall:
    /* 8th syscall argument rides in t0 from the veneer (los_syscall_entry.S):
     * park it first, t0 is scratch below. */
    GET_SYMBOL_ADDR_WITHOUT_RELAX t1, g_syscallArg8
    sw      t0, 0(t1)

    /* caller mode: 1 = U-mode */
    GET_SYMBOL_ADDR_WITHOUT_RELAX t0, g_sysMode
    LREG    t0, 0(t0)
    bnez    t0, 1f

    /* M-mode caller (kernel code locking through a veneer): sp is already a
     * kernel stack and the task's published user sp belongs to the outer
     * syscall - keep both. */
    SWITCH_SYSMODE_TO_KERNEL t0
    j       2f

1:
    /* U-mode caller: publish the user sp and switch to the task's kernel
     * stack (a task in U-mode has no live frame there, see
     * LOAD_RESUME_SP_TO_TP). Until the epilogue the task runs on its kernel
     * stack: drop INUSER so the rest of the kernel sees a kernel-context
     * task. Interrupts are still off here. */
    GET_SYMBOL_ADDR_WITHOUT_RELAX t0, g_newTask
    LREG    t0, 0(t0)
    sw      sp, TASK_CB_USER_SP(t0)             /* publish the user sp */
    lw      sp, TASK_CB_KERNEL_SP(t0)
    lhu     t1, TASK_CB_STATUS(t0)
    li      t2, ~OS_TASK_STATUS_INUSER & 0xFFFF
    and     t1, t1, t2
    sh      t1, TASK_CB_STATUS(t0)
    /* Syscall nesting: IsParamAddrInUserspace treats the pointer arguments as
     * user pointers while this is non-zero. */
    lw      t1, TASK_CB_SYSCALL_NEST_CNT(t0)
    addi    t1, t1, 1
    sw      t1, TASK_CB_SYSCALL_NEST_CNT(t0)
    SWITCH_SYSMODE_TO_KERNEL t0

2:
    PUSH_SYSCALL_FRAME t0, t1

    GET_SYMBOL_ADDR_WITHOUT_RELAX ra, OsSyscallEpilogue
    GET_SYMBOL_ADDR_WITHOUT_RELAX t1, OsExcSyscall
    csrw    MEPC, t1
    li      t1, LOSCFG_MSTATUS_M
    csrw    MSTATUS, t1
    /* With LOSCFG_ARCH_LINX_M, mret takes the privilege from MCAUSE[29:28],
     * and those bits are sticky: the ecall trap left the U-mode value there.
     * Force MPP = M (and MPIE = 1, mret re-enables MIE) for the kernel body. */
    li      t1, LOS_MCAUSE_M
    csrs    MCAUSE, t1
    mret                                        /* -> OsExcSyscall(a0-a5 args, a7 number) */

/*
 * Implementation returned: a0 = result, kernel stack, sp = syscall frame.
 * Restores the caller's CSRs, drops back to the user stack and mret's into U-mode.
 * Interrupts stay off from here to the mret: the swap (stack, g_sysMode,
 * INUSER) must not be interrupted half done, and the caller's mstatus (MIE
 * set) is written last - mret re-enables interrupts from MPIE.
 */
.align   2
OsSyscallEpilogue:
    csrrci  zero, MSTATUS, LOS_MSTATUS_MIE
    POP_SYSCALL_FRAME t3, t4, t5, t6           /* t3 = caller mstatus, t4 = caller mepc, t6 = caller ra */
#ifndef LOSCFG_ARCH_FPU_DISABLE
    fscsr   t5
#endif
    csrw    MEPC, t4
    RESTORE_SYSMODE t3, t0, t1                 /* MPP == U -> g_sysMode = 1 */
    srli    t2, t3, 11                         /* MPP of the caller */
    andi    t2, t2, 3
    bnez    t2, 1f                             /* M-mode caller: sp is its kernel sp already */
    GET_SYMBOL_ADDR_WITHOUT_RELAX t0, g_newTask
    LREG    t0, 0(t0)
    lhu     t1, TASK_CB_STATUS(t0)             /* back in user mode from here on */
    ori     t1, t1, OS_TASK_STATUS_INUSER
    sh      t1, TASK_CB_STATUS(t0)
    lw      t1, TASK_CB_SYSCALL_NEST_CNT(t0)     /* twin of the entry increment */
    addi    t1, t1, -1
    sw      t1, TASK_CB_SYSCALL_NEST_CNT(t0)
    /* Kernel-sp bookkeeping: ArchTaskSchedule rewrites TASK_CB_KERNEL_SP with
     * the deep switch position whenever the syscall body is preempted. sp is
     * back at the syscall entry position here, so publishing it restores the
     * invariant "the field = where the next U-origin entry builds its frame";
     * otherwise the entry position crawls down the stack by [trap frame +
     * sched chain] per preempted syscall until frames overwrite the box TCB.
     * The M-caller path skips this: a kernel task's field belongs to its last
     * ArchTaskSchedule save. */
    sw      sp, TASK_CB_KERNEL_SP(t0)
    SP_SWITCH_TO_USER t0
    /* Force the mret privilege below to the caller's own mode (sticky mcause
     * MPP bits, see HandleSyscall). */
    li      t0, LOS_MCAUSE_MPP
    csrrc   zero, MCAUSE, t0                   /* U caller: MPP = U */
    li      t0, LOS_MCAUSE_MPIE
    csrs    MCAUSE, t0                         /* MPIE = 1 */
    j       2f
1:
    li      t0, LOS_MCAUSE_M
    csrs    MCAUSE, t0                         /* M caller: MPP = M | MPIE */
2:
    li      t0, ~LOS_MSTATUS_MIE
    and     t3, t3, t0
    ori     t3, t3, LOS_MSTATUS_MPIE
    csrw    MSTATUS, t3
    mv      ra, t6                              /* the veneer returns through ra */
    mret

#endif /* LOSCFG_BOX */
#endif /* _LOS_ECALL_ENTRY_S */
