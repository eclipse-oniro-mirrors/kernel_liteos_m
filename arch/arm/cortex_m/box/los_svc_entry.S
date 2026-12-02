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

.syntax unified
.cpu cortex-m4
.fpu softvfp
.thumb

#include "los_offsets.h"
#include "los_box_dispatch.h"
#include "syscalls_num.h"

.equ    OS_FPU_FPCCR,        0xE000EF34
.equ    OS_FPU_LSPACT,       0x00000001

    .section .kernel.text, "ax"
    .thumb

    .global OsExcSvcCall
    .global OsSyscallEpilogue
    .type  OsExcSvcCall, %function
    .fnstart
    .cantunwind
OsExcSvcCall:
    mrs     r12, psp
    subs    r0, r12, #4
    str     lr, [r0]

    ldr     r1, =g_runTask
    ldr     r1, [r1]
    str     r0, [r1, #TASK_CB_USER_SP]
    ldrh    r2, [r1, #TASK_CB_STATUS]
    bic     r2, r2, #OS_TASK_STATUS_INUSER
    strh    r2, [r1, #TASK_CB_STATUS]
    movs    r2, #1
    str     r2, [r1, #TASK_CB_SYSCALL_NEST_CNT]

    mrs     r2, control
    bic     r2, r2, #1
    msr     control, r2
    ldr     r3, =g_sysMode
    movs    r2, #0
    str     r2, [r3]

    ldr     lr, [r12, #-4]
    ldr     r2, =OS_FPU_FPCCR
    ldr     r3, [r2]
    bic     r3, r3, #OS_FPU_LSPACT
    str     r3, [r2]

    ldr     r0, [r12]

    ldr     r3, [r12, #24]
    ldrb    r3, [r3, #-2]
    cmp     r3, #LOSCFG_SYSCALL_NUM
    bhs     __BadSyscall

    ldr     r2, =g_syscallTable
    ldr     r2, [r2, r3, lsl #3]
    cmp     r2, #0
    beq     __BadSyscall
    b       3f

__BadSyscall:
    ldr     r2, =__BadSyscallImpl
3:

    ldr     r3, [r1]

    movs    r12, #0
    tst     lr, #0x10
    it      eq
    moveq   r12, #72

    subs    r1, r3, #48
    subs    r1, r1, r12
    bic     r1, r1, #7
    str     r2, [r1, #24]
    adds    r2, r1, r12
    str     r3, [r2, #48]
    ldr     r3, =OsSyscallEpilogue
    str     r3, [r1, #20]
    ldr     r3, =0x01000000
    str     r3, [r1, #28]

    ldr     r3, [r0, #0]
    str     r3, [r1, #0]
    ldr     r3, [r0, #4]
    str     r3, [r1, #4]
    ldr     r3, [r0, #8]
    str     r3, [r1, #8]
    ldr     r3, [r0, #12]
    str     r3, [r1, #12]

    adds    r0, #16
    adds    r3, r2, #32
    ldr     r1, [r0, #0]
    str     r1, [r3, #0]
    ldr     r1, [r0, #4]
    str     r1, [r3, #4]
    ldr     r1, [r0, #8]
    str     r1, [r3, #8]
    ldr     r1, [r0, #12]
    str     r1, [r3, #12]

    subs    r1, r2, r12
    msr     psp, r1
    bx      lr
    .fnend

    .type  __BadSyscallImpl, %function
    .fnstart
    .cantunwind
__BadSyscallImpl:
    mvn     r0, #0
    bx      lr
    .fnend

    .section .usr.text, "ax"
    .thumb
    .global OsSyscallEpilogue
    .type   OsSyscallEpilogue, %function
    .thumb_func
    .fnstart
    .cantunwind
OsSyscallEpilogue:
    mrs     r12, primask
    cpsid   i

    ldr     r2, =g_runTask
    ldr     r2, [r2]

    mrs     r3, psp
    ldr     r3, [r3, #16]
    str     r3, [r2]

    ldr     sp, [r2, #TASK_CB_USER_SP]

    ldr     r3, [sp, #4]
    str     r0, [r3]
    str     r1, [r3, #4]

    ldrh    r3, [r2, #TASK_CB_STATUS]
    orr     r3, r3, #OS_TASK_STATUS_INUSER
    strh    r3, [r2, #TASK_CB_STATUS]
    movs    r3, #0
    str     r3, [r2, #TASK_CB_SYSCALL_NEST_CNT]
    ldr     r3, =g_sysMode
    movs    r0, #1
    str     r0, [r3]

    ldr     r0, [sp, #28]
    ldr     lr, [sp, #24]
    ldr     r3, [sp, #32]
    ldr     r1, [sp]
    adds    sp, #36
    tst     r1, #0x10
    it      eq
    addeq   sp, #72
    tst     r3, #0x200
    it      ne
    addne   sp, #4
    mov     r3, sp
    msr     psp, r3

    orr     r0, r0, #1
    mrs     r3, control
    orr     r3, r3, #1
    msr     primask, r12
    msr     control, r3
    bx      r0
    .fnend
