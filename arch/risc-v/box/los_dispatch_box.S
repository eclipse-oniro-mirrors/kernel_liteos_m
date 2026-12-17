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

#ifndef _LOS_DISPATCH_BOX_S
#define _LOS_DISPATCH_BOX_S

#ifdef LOSCFG_BOX

#include "arch/stack_ops.h"
#include "los_box_dispatch.h"

.global  ArchIntLock
.global  ArchIntUnLock
.global  ArchIntRestore
.global  ArchStartToRun
.global  ArchTaskSchedule

.extern  g_curBoxId
.extern  g_sysMode
.extern  g_boxLocalPool

.section .interrupt.text, "ax"

/*
 * a0: new task
 * a1: run task
 */
.align   4
ArchTaskSchedule:
    li      t0, LOS_MSTATUS_MIE | LOS_MSTATUS_MPIE
    csrrc   t1, MSTATUS, t0          /* clear MIE/MPIE, t1 = old mstatus */
    addi    sp, sp, -INT_SIZE_ON_STACK
    andi    t1, t1, LOS_MSTATUS_MIE  /* preserve old MIE */
    ori     t1, t1, 0x180            /* MPP = Machine */
    slli    t1, t1, 0x4              /* shift into MPP field */
    csrs    MSTATUS, t1
    csrw    MEPC, ra                 /* resume here after mret */

SaveRunTask:
    PUSH_CALLEE_REG
#ifndef LOSCFG_ARCH_FPU_DISABLE
    /* Save fcsr into the FPU_STATUS slot of the pre-allocated frame.
     * t2 is safe here: caller-saved regs are dead at this C call site. */
    frcsr   t2
    SREG    t2, FCSR_STACK_OFFSET(sp)
#endif
    csrr    t0, MSTATUS
    SREG    t0, 0 * REGBYTES(sp)     /* slot 0 = mstatus */
    csrr    t0, MEPC
    SREG    t0, 1 * REGBYTES(sp)     /* slot 1 = mepc */
    /* Slot 2 keeps MCAUSE: mret's privilege
     * comes from mcause[29:28], not from mstatus.MPP. The frame is built in
     * M-mode right after a trap or a previous mret, so the current mcause
     * bits are what this context must resume with. */
    csrr    t0, MCAUSE
    SREG    t0, 2 * REGBYTES(sp)     /* slot 2 = mcause */
#ifdef LOSCFG_LCMP_CUSTOM_INST16_EXTENSIONS
    /* Clear UOP cause bits in mcause (LinxCore170 LCMP extension). */
    li      t0, LOS_MCAUSE_UOP
    csrrc   zero, MCAUSE, t0
#endif

    sw      sp, TASK_CB_KERNEL_SP(a1)   /* save runTask sp */

/* a0: new task */
SwitchNewTask:
    /* Publish the new task: a trap taken right after the mret below must find
     * g_newTask pointing at the task that is now running. */
    la      t1, g_newTask
    sw      a0, 0(t1)

    /* box identity of the new task */
    lbu     t0, TASK_CB_CUR_BOX_ID(a0)
    la      t1, g_curBoxId
    sw      t0, 0(t1)

    /* protection view of the new task */
    lw      t2, TASK_CB_BOX_CB(a0)
    beqz    t2, 1f
    BOX_TEXT_ENABLE     t2, t3, t4, t5
    BOX_RODATA_ENABLE   t2, t3, t4, t5
    BOX_DATA_ENABLE     t2, t3, t4, t5
    BOX_MEM_POOL_UPDATE t2, t3, t4
    j       2f
1:
    BOX_TEXT_DISABLE    t3
    BOX_RODATA_DISABLE  t3
    BOX_DATA_DISABLE    t3
2:
    /* retrieve stack pointer */
    lw      sp, TASK_CB_KERNEL_SP(a0)

    /* g_sysMode from the mstatus that is about to be restored (slot 0) */
    lw      t0, 0 * REGBYTES(sp)
    RESTORE_SYSMODE  t0, t1, t2

    /* tp = sp the task must run on; POP_ALL_REG does not touch tp */
    LOAD_RESUME_SP_TO_TP a0

    /* The mcause MPP bits are sticky (a trap does not rewrite them), so a
     * frame saved while U bits were latched (e.g. the preemption of a task
     * serving a U-ecall) would resume kernel code in U-mode. The saved slot 2
     * value is therefore forced to the frame's own target mode from slot 0
     * (mstatus.MPP): U -> 0x08000000, M -> 0x38000000. */
    lw      t0, 2 * REGBYTES(sp)
    lw      t1, 0 * REGBYTES(sp)
    srli    t1, t1, 11
    andi    t1, t1, 3                          /* target MPP (0 = U, 3 = M) */
    beqz    t1, 4f
    li      t2, LOS_MCAUSE_M                /* MPP = M | MPIE */
    or      t0, t0, t2
    j       5f
4:
    li      t2, LOS_MCAUSE_MPP
    not     t2, t2                             /* ~MPP */
    and     t0, t0, t2
    li      t2, LOS_MCAUSE_MPIE
    or      t0, t0, t2                         /* MPP = U, MPIE = 1 */
5:
    csrw    MCAUSE, t0

    /* retrieve the registers (mstatus/mepc from slot 0/1, then full frame) */
    POP_ALL_REG

    SWITCH_TO_USER_STACK
    mret

/*
 * a0: new task
 */
.align   4
.section .text, "ax"
ArchStartToRun:
    /* disable interrupts */
    li      t0, LOS_MSTATUS_MIE
    csrrc   zero, MSTATUS, t0

    /* a0 is new task, save it on g_newTask (OsCurrTaskGet relies on this) */
    la      t1, g_newTask
    sw      a0, 0(t1)

    tail    SwitchNewTask

HalDisableIRQ:
    li      t0, (LOS_MSTATUS_MPIE | LOS_MSTATUS_MIE) /* mpie | mie */
    csrrc   zero, MSTATUS, t0
    ret

HalEnableIRQ:
    csrsi  mstatus, LOS_MSTATUS_MIE
    ret

ArchIntLock:
    csrr    a0, mstatus           /* return value */
    li      t0, LOS_MSTATUS_MIE   /* mie */
    csrrc   zero, mstatus, t0
    ret

ArchIntUnLock:
    csrr    a0, mstatus           /* return value */
    li      t0, LOS_MSTATUS_MIE   /* mie */
    csrrs   zero, mstatus, t0
    ret

ArchIntRestore:
    csrw mstatus, a0
    ret

#endif /* LOSCFG_BOX */
#endif /* _LOS_DISPATCH_BOX_S */
