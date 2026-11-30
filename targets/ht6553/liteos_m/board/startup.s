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

/*
 * HT6553 (Cortex-M4F) startup: image runs from flash, so .data/.common_data/
 * .userrd_data are copied flash->ram before main; the vector table keeps only
 * the 16 system entries (no external IRQ); clock stays at reset default (HRC 16MHz).
 */

    .syntax unified
    .cpu cortex-m4
    .fpu softvfp
    .thumb

    .extern HalExcNMI;
    .extern HalExcHardFault;
    .extern HalExcMemFault;
    .extern HalExcBusFault;
    .extern HalExcUsageFault;
    .extern HalExcSvcCall;
    .extern HalPendSV;
    .extern SysTick_Handler;
    .global Vector_Table
    .global Reset_Handler

    .section .text
    .type  Reset_Handler, %function
Reset_Handler:
    /* VTOR -> flash vector table at 0x08000000 */
    ldr  r0, =0xE000ED08
    ldr  r1, =0x08000000
    str  r1, [r0]
    /* copy .data (incl. init_array / sysinitcall) from flash to ram */
    ldr  r0, =__data_load
    ldr  r1, =__data_start
    ldr  r2, =__data_end

data_loop:
    cmp  r1, r2
    bcs  data_done
    ldr  r3, [r0, #0]
    str  r3, [r1, #0]
    add  r0, r0, #4
    add  r1, r1, #4
    b    data_loop
data_done:

    /* copy .common_data (MPU R1: common RW) from flash to ram */
    ldr  r0, =__common_data_load
    ldr  r1, =__common_data_start
    ldr  r2, =__common_data_end

common_data_loop:
    cmp  r1, r2
    bcs  common_data_done
    ldr  r3, [r0, #0]
    str  r3, [r1, #0]
    add  r0, r0, #4
    add  r1, r1, #4
    b    common_data_loop
common_data_done:

    /* copy .userrd_data (MPU R2: user read-only) from flash to ram */
    ldr  r0, =__user_readonly_data_load
    ldr  r1, =__user_readonly_data_start
    ldr  r2, =__user_readonly_data_end

userrd_data_loop:
    cmp  r1, r2
    bcs  userrd_data_done
    ldr  r3, [r0, #0]
    str  r3, [r1, #0]
    add  r0, r0, #4
    add  r1, r1, #4
    b    userrd_data_loop
userrd_data_done:

    /* zero .bss */
    ldr  r0, =__bss_start
    ldr  r1, =__bss_end
    movs r2, #0

bss_loop:
    cmp  r0, r1
    bcs  bss_done
    str  r2, [r0, #0]
    add  r0, r0, #4
    b    bss_loop
bss_done:

    /* zero .common_bss (MPU R1) */
    ldr  r0, =__common_bss_start
    ldr  r1, =__common_bss_end
    movs r2, #0

common_bss_loop:
    cmp  r0, r1
    bcs  common_bss_done
    str  r2, [r0, #0]
    add  r0, r0, #4
    b    common_bss_loop
common_bss_done:

    /* zero .userrd_bss (MPU R2) */
    ldr  r0, =__user_readonly_bss_start
    ldr  r1, =__user_readonly_bss_end
    movs r2, #0

userrd_bss_loop:
    cmp  r0, r1
    bcs  userrd_bss_done
    str  r2, [r0, #0]
    add  r0, r0, #4
    b    userrd_bss_loop
userrd_bss_done:

    ldr  sp, =__irq_stack_top
    b    main
    .size Reset_Handler, .-Reset_Handler

    .type  DefaultHandler, %function
DefaultHandler:
loop:
    b    loop
    .size DefaultHandler, .-DefaultHandler

    .section .BOOT_VECTOR_TABLE,"a",%progbits
    .type  Vector_Table, %object
Vector_Table:
    .word _estack
    .word Reset_Handler
    .word HalExcNMI
    .word HalExcHardFault
    .word HalExcMemFault
    .word HalExcBusFault
    .word HalExcUsageFault
    .word 0
    .word 0
    .word 0
    .word 0
    .word DefaultHandler
    .word DefaultHandler
    .word 0
    .word HalPendSV
    .word SysTick_Handler

    .size Vector_Table, .-Vector_Table
