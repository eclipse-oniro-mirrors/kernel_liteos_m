/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and in binary forms, with or without modification,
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

/* ARM Thumb-2 relocation coverage asset (counterpart of the RISC-V dynld_reloc.c) */

int g_rel_target = 0x1111;
volatile int g_rel_store = 0;

extern int g_dynload_krel_branch_hit;
extern int g_dynload_krel_jal_hit;
extern int g_dynload_krel_store;

#ifdef RELOC_WITH_COMMON
int g_rel_common;
#endif

void jal_target(void)
{
    g_dynload_krel_jal_hit = 1;
}

void branch_target(void)
{
    g_dynload_krel_branch_hit = 1;
}

/* R_ARM_ABS32: literal pool address materialization */
int *pcrel_get_target(void)
{
    int *p;
    __asm__ volatile(
        "ldr %0, =g_rel_target"
        : "=r"(p));
    return p;
}

/* R_ARM_ABS32: store through a literal pool address */
void pcrel_store(int v)
{
    __asm__ volatile(
        "ldr r3, =g_rel_store\n"
        "str %0, [r3]"
        :
        : "r"(v)
        : "r3", "memory");
}

/* R_ARM_ABS32: absolute store to a kernel-side symbol */
void lo12s_store(int v)
{
    __asm__ volatile(
        "ldr r3, =g_dynload_krel_store\n"
        "str %0, [r3]"
        :
        : "r"(v)
        : "r3", "memory");
}

/* R_ARM_THM_CALL (BL) */
void jal_call(void)
{
    __asm__ volatile("bl jal_target");
}

/* R_ARM_THM_JUMP24 (B.W) */
void branch_call(void)
{
    __asm__ volatile("b.w branch_target");
}

#define RELOC_SLOT(name, rtype)                                        \
    __asm__(".text\n.align 2\n.globl " name "\n" name ":\n"            \
            ".reloc " name ", " rtype ", g_rel_target\n.word 0\n")

RELOC_SLOT("g_add8_slot", "R_ARM_ABS8");
RELOC_SLOT("g_add16_slot", "R_ARM_ABS16");
RELOC_SLOT("g_add32_slot", "R_ARM_ABS32");
RELOC_SLOT("g_sub8_slot", "R_ARM_ABS12");
RELOC_SLOT("g_sub16_slot", "R_ARM_ABS16");
RELOC_SLOT("g_sub32_slot", "R_ARM_ABS32");

extern unsigned char g_add8_slot;
extern unsigned short g_add16_slot;
extern unsigned int g_add32_slot;
extern unsigned char g_sub8_slot;
extern unsigned short g_sub16_slot;
extern unsigned int g_sub32_slot;

unsigned char add8_get(void)
{
    return g_add8_slot;
}

unsigned short add16_get(void)
{
    return g_add16_slot;
}

unsigned int add32_get(void)
{
    return g_add32_slot;
}

unsigned char sub8_get(void)
{
    return g_sub8_slot;
}

unsigned short sub16_get(void)
{
    return g_sub16_slot;
}

unsigned int sub32_get(void)
{
    return g_sub32_slot;
}

int *reloc_target_addr(void)
{
    return &g_rel_target;
}

int get_rel_store(void)
{
    return g_rel_store;
}

#ifdef RELOC_WITH_COMMON
int common_inc(void)
{
    return ++g_rel_common;
}
#endif
