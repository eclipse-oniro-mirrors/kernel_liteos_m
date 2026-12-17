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

#ifndef _LOS_BOX_DISPATCH_H
#define _LOS_BOX_DISPATCH_H

#include "arch/cpu.h"

#if defined(LOSCFG_BOX) && !defined(LOSCFG_ARCH_LINX_M)
#error "LOSCFG_BOX on RISC-V requires LOSCFG_ARCH_LINX_M"
#endif

#if defined(LOSCFG_KERNEL_SIGNAL) && (LOSCFG_KERNEL_SIGNAL == 1)
#error "LOSCFG_KERNEL_SIGNAL cannot be enabled together with LOSCFG_BOX: the signal-context restore path bypasses the box state restore and would resume the task under the previous task's box state (PMP/g_curBoxId/g_boxLocalPool/g_sysMode)."
#endif

/* asm twin of los_task_base.h (which cannot be included from .S). */
#ifndef OS_TASK_STATUS_INUSER
#define OS_TASK_STATUS_INUSER       0x0200
#endif

/*
 * mcause carries the trap state of the interrupted context (LOSCFG_ARCH_LINX_M):
 * MPP in bits 29:28 and MPIE in bit 27. The trap vector
 * and the dispatcher keep mcause in frame slot 2 (TaskContext.mcause) and
 * write it back before mret; a fresh task frame must start with a valid value.
 */
#define LOS_MCAUSE_MPP              0x30000000
#define LOS_MCAUSE_MPIE             0x08000000
#define LOS_MCAUSE_M                (LOS_MCAUSE_MPIE | LOS_MCAUSE_MPP)
#define LOS_MCAUSE_U                (LOS_MCAUSE_MPIE)
#define LOS_MCAUSE_INT              0x80000000U
#define MCAUSE_CODE_MASK            0x00000FFF   /* exception code inside mcause */
#define MCAUSE_ECALL_U               8
#define MCAUSE_ECALL_M               11

/* mstatus of a frame returning to U-mode: MPP = U, MPIE = 1 (mret restores
 * MIE from it) and the FPU enabled. MIE stays clear so that the dispatcher's
 * csrw mstatus before POP_ALL_REG opens no interrupt window during the pop. */
#ifndef LOS_MSTATUS_U
#ifndef LOSCFG_ARCH_FPU_DISABLE
#define LOS_MSTATUS_U               (LOS_MSTATUS_MPIE | LOS_MSTATUS_FS)
#else
#define LOS_MSTATUS_U               (LOS_MSTATUS_MPIE)
#endif
#endif

/*
 * PMP entries of the dynamic box switch (BOX_PMP_TEXT_ENTRY / BOX_PMP_RODATA_ENTRY /
 * BOX_PMP_DATA_ENTRY) are board-defined: the board's los_builddef_target.h names
 * them and its pmp_init.c must leave them OFF and never locked. The rodata entry
 * covers the upper half of the box text slot (the board boxes.ld pads .rodata to
 * the slot midpoint) because the MML code byte 0x9E is execute-only for U-mode
 * (cfg table below).
 */

/* pmpcfg byte for a NAPOT region (A = NAPOT). */
#define PMP_CFG_NAPOT               0x18
#define PMP_CFG_R                   0x01
#define PMP_CFG_W                   0x02
#define PMP_CFG_X                   0x04
#define PMP_CFG_L                   0x80

/*
 * pmpcfg bytes of the dynamic entries. LOSCFG_ARCH_LINX_M cores run with
 * mseccfg.MML = 1: L selects the audience (1 = M-mode rule, 0 = U-mode rule)
 * and the R/W/X patterns follow the MML table:
 *   0x1D  L=0 R+X : U RX, M none       0x1B  L=0 R+W : U RW, M none
 *   0x1E  L=0 W+X : U RW, M RW (shared data)
 *   0x9E  L=1 W+X : U X ONLY, M RX (shared code). A U-mode LOAD from a 0x9E
 *         region faults, so code and read-only data need SEPARATE entries.
 *   0x9F  L=1 R+W+X : U R, M R (shared read-only data)
 *   0x9D  L=1 R+X : M RX, U none       0x9B  L=1 R+W : M RW, U none
 * With MMWP = 1 an M-mode access matching no entry (or only a U-only one) is
 * denied, so the plain "NAPOT|R|W" data byte (0x1B) would lock the kernel out
 * of the box stack during syscalls; the data entry must use the shared encoding.
 * Overridable for other boards.
 */
#ifndef BOX_PMP_TEXT_CFG
#define BOX_PMP_TEXT_CFG            (PMP_CFG_L | PMP_CFG_NAPOT | PMP_CFG_W | PMP_CFG_X)  /* 0x9E */
#endif
#ifndef BOX_PMP_RODATA_CFG
#define BOX_PMP_RODATA_CFG          (PMP_CFG_L | PMP_CFG_NAPOT | PMP_CFG_R | PMP_CFG_W | PMP_CFG_X)  /* 0x9F */
#endif
#ifndef BOX_PMP_DATA_CFG
#define BOX_PMP_DATA_CFG            (PMP_CFG_NAPOT | PMP_CFG_W | PMP_CFG_X)              /* 0x1E */
#endif
#define PMP_CFG_OFF                 0x00

/* pmpaddr registers hold addr >> 2. */
#ifndef PMPADDR_ALIGN_BIT
#define PMPADDR_ALIGN_BIT           2
#endif
/* First pmpcfg CSR; entry i lives in pmpcfg(i / 4), byte (i % 4). */
#ifndef PMPCFG0
#define PMPCFG0                     0x3A0
#endif

#ifdef __ASSEMBLER__

#include "arch/stack_ops.h"
#include "los_offsets.h"

/* --------------------------------------------------------------------------
 * Symbol helpers
 * -------------------------------------------------------------------------- */

/* \reg = &\sym without relaxation (needed for symbols that must not be
 * relaxed against gp: the ecall entry sets mepc/ra to kernel addresses that
 * the dispatch compares against). */
.macro GET_SYMBOL_ADDR_WITHOUT_RELAX reg, sym
    .option push
    .option norelax
    la      \reg, \sym
    .option pop
.endm

/* --------------------------------------------------------------------------
 * g_sysMode bookkeeping (1 = the resumed context executes in U-mode)
 * -------------------------------------------------------------------------- */

/* g_sysMode = (mstatus.MPP == U) ? 1 : 0, from the mstatus value in \statusReg.
 * Clobbers \tmp0, \tmp1. */
.macro RESTORE_SYSMODE statusReg, tmp0, tmp1
    srli    \tmp0, \statusReg, 11
    andi    \tmp0, \tmp0, 3
    seqz    \tmp0, \tmp0
    la      \tmp1, g_sysMode
    sw      \tmp0, 0(\tmp1)
.endm

/* g_sysMode = 0 (we are entering the kernel). Clobbers \tmp0. */
.macro SWITCH_SYSMODE_TO_KERNEL tmp0
    la      \tmp0, g_sysMode
    sw      zero, 0(\tmp0)
.endm

/* --------------------------------------------------------------------------
 * Privilege level of the interrupted / resumed context
 *
 * The trap origin is not read from mcause: with LOSCFG_ARCH_LINX_M mcause
 * keeps the MPP of the last trap (the syscall path never rewrites it), so an
 * interrupt arriving inside a syscall body still reads "U" in mcause[29:28].
 * The trap vector takes the origin from g_sysMode (1 = the context runs in
 * U-mode) and keeps it in frame slot 3 for the return path. A dispatched
 * frame carries its target mode in slot 0 (mstatus.MPP).
 * -------------------------------------------------------------------------- */

/* --------------------------------------------------------------------------
 * User / kernel stack selection
 * -------------------------------------------------------------------------- */

/* Load into tp the sp the resumed context must run on:
 *   tp = (frame mstatus.MPP == U) ? task->userStackPointer : frame + INT_SIZE_ON_STACK.
 * \taskReg holds the new task (a0 in ArchTaskSchedule). Must run BEFORE
 * POP_ALL_REG, which restores everything except tp/gp/sp and leaves
 * sp = frame + INT_SIZE_ON_STACK for a kernel context.
 *
 * Keyed on the frame's MPP, not on INUSER: only the crafted first-run frame
 * of a box task returns directly to U-mode. Every ArchTaskSchedule frame
 * returns into kernel code (mepc = ra continuation, MPP = M), even when the
 * task was preempted in U-mode or inside a syscall body; HalTrapVector's
 * return path then switches to the user stack from TASK_CB_USER_SP.
 * Resuming such a frame on the user stack made HalTrapVector read
 * mepc/mstatus from user memory.
 *
 * A task returning to U-mode has no live frame on its kernel stack: its top
 * (frame + INT_SIZE_ON_STACK) is published to TASK_CB_KERNEL_SP so that the
 * next trap from U-mode (SP_SWITCH_TO_KERNEL) builds its frame there.
 * Clobbers tp, t0, t1. */
.macro LOAD_RESUME_SP_TO_TP taskReg
    lw      t0, 0 * REGBYTES(sp)              /* slot 0 = mstatus of the frame */
    srli    t0, t0, 11
    andi    t0, t0, 3                          /* MPP */
    bnez    t0, 1f
    lw      tp, TASK_CB_USER_SP(\taskReg)
    addi    t1, sp, INT_SIZE_ON_STACK
    sw      t1, TASK_CB_KERNEL_SP(\taskReg)    /* kernel stack drained */
    j       2f
1:
    addi    tp, sp, INT_SIZE_ON_STACK
2:
.endm

/* sp = tp (after POP_ALL_REG). */
.macro SWITCH_TO_USER_STACK
    mv      sp, tp
.endm

/* A trap from U-mode arrives with sp on the user stack: publish it and switch
 * to the task's kernel stack (TASK_CB_KERNEL_SP, its top; a task in U-mode
 * has no live frame there). \taskReg = the task (g_newTask). */
.macro SP_SWITCH_TO_KERNEL taskReg
    sw      sp, TASK_CB_USER_SP(\taskReg)     /* publish the user sp */
    lw      sp, TASK_CB_KERNEL_SP(\taskReg)
.endm

/* Return to U-mode: sp = the task's published user sp. \tmp = scratch. */
.macro SP_SWITCH_TO_USER tmp
    GET_SYMBOL_ADDR_WITHOUT_RELAX \tmp, g_newTask
    LREG    \tmp, 0(\tmp)
    LREG    sp, TASK_CB_USER_SP(\tmp)
.endm

/* --------------------------------------------------------------------------
 * Syscall frame (los_ecall_entry.S)
 *
 * HandleSyscall enters the implementation through mret (mepc = OsExcSyscall,
 * ra = OsSyscallEpilogue), so the body runs as a normal C function and
 * returns to the epilogue through ra. The caller's CSRs are kept in a
 * 4-word frame on the stack the body runs on:
 *   [0] mstatus  [1] mepc + 4  [2] fcsr  [3] the caller's ra
 *
 * Slot 3: the entry needs ra to return into the epilogue, and the user
 * veneers ("li a7, n; ecall; ret") keep the user's return address in ra and
 * expect it intact after the ecall.
 * -------------------------------------------------------------------------- */
.equ    SYSCALL_FRAME_SIZE,    (4 * REGBYTES)

/* Clobbers \st, \pc. */
.macro PUSH_SYSCALL_FRAME st, pc
    addi    sp, sp, -SYSCALL_FRAME_SIZE
    csrr    \st, MSTATUS
    SREG    \st, 0 * REGBYTES(sp)
    csrr    \pc, MEPC
    addi    \pc, \pc, 4                         /* resume after the ecall */
    SREG    \pc, 1 * REGBYTES(sp)
#ifndef LOSCFG_ARCH_FPU_DISABLE
    frcsr   \pc
#else
    li      \pc, 0
#endif
    SREG    \pc, 2 * REGBYTES(sp)
    SREG    ra, 3 * REGBYTES(sp)               /* caller's ra (see below) */
.endm

/* \st = caller mstatus, \pc = caller mepc, \fcsr = caller fcsr,
 * \ret = caller ra. */
.macro POP_SYSCALL_FRAME st, pc, fcsr, ret
    LREG    \st, 0 * REGBYTES(sp)
    LREG    \pc, 1 * REGBYTES(sp)
#ifndef LOSCFG_ARCH_FPU_DISABLE
    LREG    \fcsr, 2 * REGBYTES(sp)
#else
    li      \fcsr, 0
#endif
    LREG    \ret, 3 * REGBYTES(sp)
    addi    sp, sp, SYSCALL_FRAME_SIZE
.endm

/* --------------------------------------------------------------------------
 * PMP box switch (entries BOX_PMP_TEXT_ENTRY / BOX_PMP_DATA_ENTRY)
 * -------------------------------------------------------------------------- */

/* Clear the whole pmpcfg byte of entry \entry (region OFF). Clobbers \tmp.
 * The CSR operand must stay a "+ /" constant expression for the BiSheng
 * integrated assembler ("csrrc x0, csr, rs" is the 3-operand base form). */
.macro PMP_CLEAR_ENTRY entry, tmp
    li      \tmp, 0xFF << ((\entry & 0x3) << 3)
    csrrc   x0, PMPCFG0 + (\entry) / 4, \tmp
.endm

/* Program entry \entry as NAPOT over [\base, \base + \size) with cfg byte \cfg.
 * \base and \size are registers (size = power of two, base aligned - enforced by
 * the board linker script). \size may be the same register as \tmpCfg: it is
 * consumed by the first instruction before \tmpCfg is written. */
.macro PMP_SET_NAPOT_ENTRY entry, base, size, cfg, tmpAddr, tmpCfg
    srli    \tmpAddr, \size, 1
    addi    \tmpAddr, \tmpAddr, -1
    or      \tmpAddr, \tmpAddr, \base
    srli    \tmpAddr, \tmpAddr, PMPADDR_ALIGN_BIT
    csrw    pmpaddr\entry, \tmpAddr
    PMP_CLEAR_ENTRY \entry, \tmpCfg
    li      \tmpCfg, (\cfg) << ((\entry & 0x3) << 3)
    csrrs   x0, PMPCFG0 + (\entry) / 4, \tmpCfg
.endm

/* \boxCb = LosBoxCB* of the box being entered.
 *
 * The text slot [boxTextStartAddr, boxTextEndAddr) is split in half (both
 * halves stay legal NAPOT ranges for any power-of-two slot): the lower half
 * holds the code (entry 21, MML 0x9E: U X / M RX), the upper half the
 * read-only data (entry 16, MML 0x9F: U R / M R). The board boxes.ld pads
 * .rodata to the midpoint; both halves derive from the same two layout
 * fields, so no box-CB layout change is needed. */
.macro BOX_TEXT_ENABLE boxCb, tmp0, tmp1, tmp2
    lw      \tmp0, BOX_CB_LAYOUT0_TEXT_START(\boxCb)
    lw      \tmp1, BOX_CB_LAYOUT0_TEXT_END(\boxCb)
    sub     \tmp1, \tmp1, \tmp0
    srli    \tmp1, \tmp1, 1
    PMP_SET_NAPOT_ENTRY BOX_PMP_TEXT_ENTRY, \tmp0, \tmp1, BOX_PMP_TEXT_CFG, \tmp2, \tmp1
.endm

.macro BOX_RODATA_ENABLE boxCb, tmp0, tmp1, tmp2
    lw      \tmp0, BOX_CB_LAYOUT0_TEXT_START(\boxCb)
    lw      \tmp1, BOX_CB_LAYOUT0_TEXT_END(\boxCb)
    sub     \tmp1, \tmp1, \tmp0
    srli    \tmp1, \tmp1, 1
    add     \tmp0, \tmp0, \tmp1
    PMP_SET_NAPOT_ENTRY BOX_PMP_RODATA_ENTRY, \tmp0, \tmp1, BOX_PMP_RODATA_CFG, \tmp2, \tmp1
.endm

.macro BOX_DATA_ENABLE boxCb, tmp0, tmp1, tmp2
    lw      \tmp0, BOX_CB_LAYOUT0_DATA_START(\boxCb)
    lw      \tmp1, BOX_CB_LAYOUT0_DATA_END(\boxCb)
    sub     \tmp1, \tmp1, \tmp0
    PMP_SET_NAPOT_ENTRY BOX_PMP_DATA_ENTRY, \tmp0, \tmp1, BOX_PMP_DATA_CFG, \tmp2, \tmp1
.endm

.macro BOX_TEXT_DISABLE tmp
    PMP_CLEAR_ENTRY BOX_PMP_TEXT_ENTRY, \tmp
.endm

.macro BOX_RODATA_DISABLE tmp
    PMP_CLEAR_ENTRY BOX_PMP_RODATA_ENTRY, \tmp
.endm

.macro BOX_DATA_DISABLE tmp
    PMP_CLEAR_ENTRY BOX_PMP_DATA_ENTRY, \tmp
.endm

/* Kernel code/data is reachable from M-mode without any PMP grant (non-locked
 * entries never restrict M-mode), so there is nothing to enable here. */
.macro KERNEL_DATA_TEXT_ENABLE
.endm

/* Per-box peripheral gating is not implemented. */
.macro IO_MEM_ENABLE
.endm

.macro IO_MEM_DISABLE
.endm

/* --------------------------------------------------------------------------
 * Box memory pool
 * -------------------------------------------------------------------------- */

/* g_boxLocalPool[0] = \boxCb->layout[0].boxMemPoolAddr. Clobbers \tmp0, \tmp1. */
.macro BOX_MEM_POOL_UPDATE boxCb, tmp0, tmp1
    lw      \tmp0, BOX_CB_LAYOUT0_MEMPOOL(\boxCb)
    la      \tmp1, g_boxLocalPool
    sw      \tmp0, 0(\tmp1)
.endm

#endif /* __ASSEMBLER__ */

#endif /* _LOS_BOX_DISPATCH_H */
