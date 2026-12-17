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
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * hispark_hiditing (HI3322, RISC-V) board box configuration: the two demo
 * boxes of box/usr_demo. Twin of targets/stm32f407vet6/.../boxes_conf.h;
 * the slot geometry comes from board/board.ld.in (see the header comment
 * there) and must agree with the PMP table in board/pmp_init.c.
 */

#ifndef BOXES_CONF_H
#define BOXES_CONF_H

#include "los_typedef.h"
/* LOS_BOX_BASE_ID / LOSCFG_BASE_BOX_MAX_LIMIT / OS_BOX_MEM_LAYOUT_NUM live in
 * los_box_pri.h; include it so this header is self-sufficient for LOS_BOXA_ID
 * below. */
#include "los_box_pri.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* PMP slot geometry (board.ld.in MEMORY). Every window is power-of-two sized
 * and naturally aligned: arch/risc-v/box/los_box_pmp.c programs them as
 * NAPOT entries. */
#define COMMON_FLASH_BASE          0x26200000u
#define COMMON_FLASH_SIZE          0x00040000u   /* 256K, PMP 18 (U: R+X) */
#define BOX_A_CODE_SLOT_BASE       0x26240000u   /* 128K, PMP 21 (dynamic) */
#define BOX_A_CODE_SLOT_SIZE       0x00020000u
#define BOX_B_CODE_SLOT_BASE       0x26280000u
#define BOX_B_CODE_SLOT_SIZE       0x00020000u
#define USER_READONLY_RAM_BASE     0x10010000u   /* 32K,  PMP 24 (U: R) */
#define USER_READONLY_RAM_SIZE     0x00008000u
#define COMMON_RAM_BASE            0x10018000u   /* 8K,   PMP 23 (U: R+W) */
#define COMMON_RAM_SIZE            0x00002000u
/* Both data slots are 64K: the boxA usr mem suite needs the heap
 * (ItLosBoxUsrMem006 alone needs 0x4e08). NAPOT needs power-of-two, naturally
 * aligned ranges: boxA 64K @0x10020000, boxB 64K @0x10030000; DTCM (kernel
 * RAM) starts at 0x10040000. */
#define BOX_A_DATA_SLOT_BASE       0x10020000u   /* 64K,  PMP 22 (dynamic) */
#define BOX_A_DATA_SLOT_SIZE       0x00010000u
#define BOX_B_DATA_SLOT_BASE       0x10030000u
#define BOX_B_DATA_SLOT_SIZE       0x00010000u

#define LOS_BOXA_ID             (0U + (UINT16)LOS_BOX_BASE_ID)
/* 0x2000: the box user stack hosts the U-mode print path (OsVprintf's 256B
 * buffer plus the formatter) and, because the trap frame is pushed on the
 * USER stack before the entry switches to the kernel stack, another 416B per
 * trap with the FPU enabled. Costs 4KB of the box data slot, so the box heap
 * shrinks by the same amount. */
#define LOS_BOXA_STACK_SIZE     0x2000
extern UINT8 g_boxaStack[LOS_BOXA_STACK_SIZE];
extern void boxAEntry(void);
extern char __boxA_text_start;
extern char __boxA_text_end;
extern char __boxA_rodata_start;
extern char __boxA_rodata_end;
extern char __boxA_data_start;
extern char __boxA_data_end;
extern char __boxA_data_load_start;
extern char __boxA_data_load_end;
extern char __boxA_bss_start;
extern char __boxA_bss_end;
extern char __boxA_heap_start;
extern char __boxA_heap_end;
#define BOXA_TEXT_START         ((UINTPTR)(&__boxA_text_start))
#define BOXA_TEXT_END           ((UINTPTR)(&__boxA_text_end))
#define BOXA_RODATA_START       ((UINTPTR)(&__boxA_rodata_start))
#define BOXA_RODATA_END         ((UINTPTR)(&__boxA_rodata_end))
#define BOXA_DATA_START         ((UINTPTR)(&__boxA_data_start))
#define BOXA_DATA_END           ((UINTPTR)(&__boxA_data_end))
#define BOXA_DATA_LOAD_START    ((UINTPTR)(&__boxA_data_load_start))
#define BOXA_DATA_LOAD_END      ((UINTPTR)(&__boxA_data_load_end))
#define BOXA_DATA_LOAD_SIZE     (BOXA_DATA_LOAD_END - BOXA_DATA_LOAD_START)
#define BOXA_BSS_START          ((UINTPTR)(&__boxA_bss_start))
#define BOXA_BSS_END            ((UINTPTR)(&__boxA_bss_end))
#define BOXA_BSS_SIZE           (BOXA_BSS_END - BOXA_BSS_START)
#define OS_BOXA_POOL_ADDR       ((UINTPTR)(&__boxA_heap_start))
#define OS_BOXA_POOL_END_ADDR   ((UINTPTR)(&__boxA_heap_end))
#define BOXA_HEAP_SIZE          (OS_BOXA_POOL_END_ADDR - OS_BOXA_POOL_ADDR)

#define LOS_BOXB_ID             (1U + (UINT16)LOS_BOX_BASE_ID)
/* Same reason as LOS_BOXA_STACK_SIZE above: keep the two worlds symmetric. */
#define LOS_BOXB_STACK_SIZE     0x2000
extern UINT8 g_boxbStack[LOS_BOXB_STACK_SIZE];
/* Second user stack for the kernel box suite's churn case (It_los_box_015). */
extern UINT8 g_boxbTestStack[LOS_BOXB_STACK_SIZE];
extern void boxBEntry(void);
extern void boxBChurnEntry(void);
extern char __boxB_text_start;
extern char __boxB_text_end;
extern char __boxB_rodata_start;
extern char __boxB_rodata_end;
extern char __boxB_data_start;
extern char __boxB_data_end;
extern char __boxB_data_load_start;
extern char __boxB_data_load_end;
extern char __boxB_bss_start;
extern char __boxB_bss_end;
extern char __boxB_heap_start;
extern char __boxB_heap_end;
#define BOXB_TEXT_START         ((UINTPTR)(&__boxB_text_start))
#define BOXB_TEXT_END           ((UINTPTR)(&__boxB_text_end))
#define BOXB_RODATA_START       ((UINTPTR)(&__boxB_rodata_start))
#define BOXB_RODATA_END         ((UINTPTR)(&__boxB_rodata_end))
#define BOXB_DATA_START         ((UINTPTR)(&__boxB_data_start))
#define BOXB_DATA_END           ((UINTPTR)(&__boxB_data_end))
#define BOXB_DATA_LOAD_START    ((UINTPTR)(&__boxB_data_load_start))
#define BOXB_DATA_LOAD_END      ((UINTPTR)(&__boxB_data_load_end))
#define BOXB_DATA_LOAD_SIZE     (BOXB_DATA_LOAD_END - BOXB_DATA_LOAD_START)
#define BOXB_BSS_START          ((UINTPTR)(&__boxB_bss_start))
#define BOXB_BSS_END            ((UINTPTR)(&__boxB_bss_end))
#define BOXB_BSS_SIZE           (BOXB_BSS_END - BOXB_BSS_START)
#define OS_BOXB_POOL_ADDR       ((UINTPTR)(&__boxB_heap_start))
#define OS_BOXB_POOL_END_ADDR   ((UINTPTR)(&__boxB_heap_end))
#define BOXB_HEAP_SIZE          (OS_BOXB_POOL_END_ADDR - OS_BOXB_POOL_ADDR)

#ifdef __cplusplus
}
#endif
#endif /* BOXES_CONF_H */
