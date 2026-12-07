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

#ifdef LOSCFG_BOX

#include "los_offsets.h"
#include "los_box_dispatch.h"

    .syntax unified
    .arch    armv7e-m
    .thumb

    .section .usr.text.OsUserspaceEnter, "ax"
    .global  OsUserspaceEnter
    .type    OsUserspaceEnter, %function
    .thumb_func
OsUserspaceEnter:
    cpsid    i

    ldr      r4, =g_runTask
    ldr      r4, [r4]
    ldrh     r5, [r4, #TASK_CB_STATUS]
    ldr      r6, =OS_TASK_STATUS_INUSER
    orrs     r5, r5, r6
    strh     r5, [r4, #TASK_CB_STATUS]

    ldr      r5, [r4, #TASK_CB_USER_SP]
    ldr      r6, [r4]
    adds     r6, r6, #204
    msr      msp, r6
    msr      psp, r5

    ldr      r7, =g_sysMode
    movs     r8, #1
    str      r8, [r7]

    cpsie    i
    movs     r8, #3
    msr      control, r8
    isb

    adds     r5, r5, #100
    ldmfd    r5!, {r0-r3, r12, lr}
    ldr      r8, [r5]
    bx       r8

    .size    OsUserspaceEnter, . - OsUserspaceEnter

#endif /* LOSCFG_BOX */
