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

#ifndef _LOS_SYSCALL_ENTRY_S
#define _LOS_SYSCALL_ENTRY_S

#ifdef LOSCFG_BOX

#include "syscalls_num.h"

.macro SYSCALL name, n
    .section .usr.text.\name, "ax"
    .global \name
    .type \name, @function
\name:
    /* C ABI: an 8th integer argument arrives in a7, which the ecall needs for
     * the syscall number. Park it in t0: HandleSyscall stores t0 into
     * g_syscallArg8 before anything else runs (interrupts are off there), and
     * OsExcSyscall passes that slot as the 8th argument. */
    mv      t0, a7
    li      a7, \n
    ecall
    ret
    .size \name, .-\name
.endm

#define LITEOS_SYSCALL_DEF(n, ret, name, arg...)       SYSCALL name, n

#include "syscalls_def.h"

/*
 * Return address crafted into a new box task's user context (los_box_task.c):
 * when the user entry function returns, exit through the syscall instead of
 * falling off the user stack.
 */
    .section .usr.text.OsUsrTaskExit, "ax"
    .global OsUsrTaskExit
    .type OsUsrTaskExit, @function
OsUsrTaskExit:
    li      a0, 0
    li      a7, SYSCALL_NUM_TASK_USR_EXIT
    ecall
1:
    j       1b                          /* unreachable: exit never returns */
    .size OsUsrTaskExit, .-OsUsrTaskExit

#endif /* LOSCFG_BOX */
#endif /* _LOS_SYSCALL_ENTRY_S */
