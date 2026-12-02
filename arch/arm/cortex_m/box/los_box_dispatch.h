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

#include "los_offsets.h"

#if defined(LOSCFG_KERNEL_SIGNAL) && (LOSCFG_KERNEL_SIGNAL == 1)
#error "LOSCFG_KERNEL_SIGNAL cannot be enabled together with LOSCFG_BOX: the signal-context restore path " \
    "bypasses BOX_PENDSV_RESTORE and would resume the task under the previous task's box state " \
    "(MPU/g_curBoxId/g_boxLocalPool/g_sysMode). See kernel/extended/signal/Kconfig."
#endif
#if (LOSCFG_SECURE == 1)
#error "LOSCFG_SECURE cannot be enabled together with LOSCFG_BOX: both use taskStatus bit 0x0200 " \
    "(OS_TASK_FLAG_USER_TASK as a static task attribute, OS_TASK_STATUS_INUSER as the current " \
    "user/kernel mode of the running task) and los_dispatch_box.S replaces the SECURE dispatch path."
#endif
#define OS_TASK_STATUS_INUSER 0x0200

.macro BOX_PENDSV_SAVE
    ldrh    r2, [r6, #TASK_CB_STATUS]
    tst     r2, #OS_TASK_STATUS_INUSER
    beq     9\@f
    str     r0, [r6, #TASK_CB_USER_SP]
    ldr     r0, [r6]
9\@:
.endm

.macro BOX_PENDSV_RESTORE
    ldrb    r4, [r0, #TASK_CB_CUR_BOX_ID]
    ldr     r5, =g_curBoxId
    str     r4, [r5]
    ldr     r2, [r0, #TASK_CB_BOX_CB]
    cmp     r2, r3
    beq     9\@f
#ifdef LOSCFG_KERNEL_DYNLOAD
    push    {r0, r1, r2, r3, r12, lr}
    bl      OsDlMemProtSwitch
    pop     {r0, r1, r2, r3, r12, lr}
#endif
    cbz     r2, 8\@f
    ldr     r4, [r2, #BOX_CB_LAYOUT0_MEMPOOL]
    push    {r0, r1, r12, lr}
    mov     r0, r2
    bl      BoxMpuSwitch
    pop     {r0, r1, r12, lr}
    ldr     r5, =g_boxLocalPool
    str     r4, [r5]
8\@:
9\@:
    ldrh    r2, [r0, #TASK_CB_STATUS]
    mrs     r3, control
    bic     r3, r3, #1
    tst     r2, #OS_TASK_STATUS_INUSER
    itt     ne
    ldrne   r1, [r0, #TASK_CB_USER_SP]
    orrne   r3, r3, #1
    msr     control, r3
    ldr     r2, =g_sysMode
    and     r3, r3, #1
    str     r3, [r2]
.endm
