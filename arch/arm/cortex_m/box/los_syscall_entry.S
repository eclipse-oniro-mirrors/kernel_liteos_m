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

    .section .usr.text, "ax"
    .thumb

    .extern g_sysMode

.macro SYSCALL name, num
    .global \name
    .type  \name, %function
    .fnstart
\name:
    push    {r0-r3}
    mrs     r1, ipsr
    cmp     r1, #0
    bne     1f
    ldr     r1, =g_sysMode
    ldr     r1, [r1]
    cmp     r1, #0
    beq     1f
    mov     r0, sp
    svc     \num
    pop     {r0-r3}
    bx      lr
1:
    pop     {r0-r3}
    b       SYS_\name
    .pool
    .fnend
.endm

#define LITEOS_SYSCALL_DEF(num, ret, name, args...) SYSCALL name, num
#include "syscalls_num.h"
#include "syscalls_def.h"

    .section .usr.text.OsUsrTaskExit, "ax"
    .thumb
    .global OsUsrTaskExit
    .type  OsUsrTaskExit, %function
    .thumb_func
    .fnstart
OsUsrTaskExit:
    movs    r0, #0
    push    {r0-r3}
    mov     r0, sp
    svc     SYSCALL_NUM_TASK_USR_EXIT
1:
    b       1b
    .fnend
