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

#ifndef _MEMMAP_CONFIG_H
#define _MEMMAP_CONFIG_H

#include "los_typedef.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/*
 * Memory map manifest for the kernel/user MPU isolation layout.
 * Must match liteos.ld MEMORY and box/boxes_cfg/boxes.ld; content bounds come
 * from the linker symbols below.
 *
 * v7-M MPU (8 regions, 5 used):
 *   R0 common text   R1 common data   R2 user read-only
 *   R3 current box code (rewritten on box switch)
 *   R4 current box data (rewritten on box switch)
 * Kernel flash/RAM, CCM and peripherals have no region: reached through the
 * PRIVDEFENA background map, user access faults.
 */

/* Flash 512KB @0x08000000. Kernel 128K; COMMON owns the 256K tail; the
 * layout ends exactly at the 512KB boundary. */
#ifdef LOSCFG_TEST_KERNEL_COVERAGE
/* Coverage measurement layout (512K board-flashable, mirrors liteos.ld.in):
 * kernel 320K, boxes 32K @0x08050000/0x08058000, COMMON 128K @0x08060000.
 * MPU region sizes below only need to cover the USED part of each slot. */
#define KERNEL_FLASH_SIZE           0x00050000UL   /* 320K, no MPU region */
#define BOX_A_CODE_SLOT_BASE        0x08050000UL   /* 32K,  MPU R3 (dynamic) */
#define BOX_B_CODE_SLOT_BASE        0x08058000UL
#define COMMON_FLASH_BASE           0x08060000UL   /* 128K, MPU R0 - last region */
#else
#define KERNEL_FLASH_SIZE           0x00030000UL
#define BOX_A_CODE_SLOT_BASE        0x08030000UL   /* 32K,  MPU R3 (dynamic) */
#define BOX_B_CODE_SLOT_BASE        0x08038000UL
#define COMMON_FLASH_BASE           0x08040000UL   /* 256K, MPU R0 - last region */
#endif
#define KERNEL_FLASH_BASE           0x08000000UL   /* no MPU region */
#define BOX_A_CODE_SLOT_SIZE        0x00010000UL
#define BOX_B_CODE_SLOT_SIZE        0x00010000UL
#define COMMON_FLASH_SIZE           0x00040000UL

/* SRAM 128KB @0x20000000 */
#define KERNEL_RAM_BASE             0x20000000UL
#ifdef LOSCFG_TEST_KERNEL_COVERAGE
/* Coverage measurement map - mirrors the liteos.ld.in coverage RAM branch
 * (instrumented .bss needs the full 64K kernel slot). */
#define KERNEL_RAM_SIZE             0x00010000UL   /* 64K,  no MPU region */
#define COMMON_RAM_BASE             0x20010000UL   /* 16K,  MPU R1 */
#define COMMON_RAM_SIZE             0x00004000UL
#define USER_READONLY_RAM_BASE      0x20014000UL   /* 16K,  MPU R2 */
#define USER_READONLY_RAM_SIZE      0x00004000UL
#else
/* Stock map (M6Z-BG): dead KERNEL_RAM tail reclaimed, COMMON/USER_RO
 * doubled. */
#define KERNEL_RAM_SIZE             0x00008000UL   /* 32K,  no MPU region (CCM heap era) */
#define COMMON_RAM_BASE             0x20008000UL   /* 32K,  MPU R1 */
#define COMMON_RAM_SIZE             0x00008000UL
#define USER_READONLY_RAM_BASE      0x20010000UL   /* 32K,  MPU R2 */
#define USER_READONLY_RAM_SIZE      0x00008000UL
#endif
#define BOX_A_DATA_SLOT_BASE        0x20018000UL   /* 16K,  MPU R4 (dynamic) */
#define BOX_A_DATA_SLOT_SIZE        0x00004000UL
#define BOX_B_DATA_SLOT_BASE        0x2001C000UL
#define BOX_B_DATA_SLOT_SIZE        0x00004000UL

/* CCM 64KB @0x10000000, kernel only, DMA cannot reach it */
#define CCM_RAM_BASE                0x10000000UL
#define CCM_RAM_SIZE                0x00010000UL

extern CHAR __boot_vector_start;
extern CHAR __boot_vector_end;
extern CHAR __text_start;
extern CHAR __kernel_text_end;
extern CHAR __data_start;
extern CHAR __data_end;
extern CHAR __bss_start;
extern CHAR __bss_end;
/* match target_config.h: extern unsigned int __heap_start */
extern UINT32 __heap_start;
extern UINT32 __heap_end;
extern CHAR __common_text_start;
extern CHAR __common_rodata_start;
extern CHAR __common_rodata_end;
extern CHAR __common_text_end;
extern CHAR __common_data_start;
extern CHAR __common_data_end;
extern CHAR __common_bss_start;
extern CHAR __common_bss_end;
extern CHAR __user_readonly_data_start;
extern CHAR __user_readonly_data_end;
extern CHAR __user_readonly_bss_start;
extern CHAR __user_readonly_bss_end;
extern CHAR __ccm_start;
extern CHAR __ccm_end;
extern unsigned char __ccm_heap_start;
extern unsigned char __ccm_heap_end;
extern unsigned char __ccm_heap_size;
extern CHAR __boxA_text_start;
extern CHAR __boxA_text_end;
extern CHAR __boxA_rodata_start;
extern CHAR __boxA_rodata_end;
extern CHAR __boxA_data_start;
extern CHAR __boxA_data_end;
extern CHAR __boxA_data_load_start;
extern CHAR __boxA_data_load_end;
extern CHAR __boxA_bss_start;
extern CHAR __boxA_bss_end;
extern CHAR __boxA_heap_start;
extern CHAR __boxA_heap_end;
extern CHAR __boxB_text_start;
extern CHAR __boxB_text_end;
extern CHAR __boxB_rodata_start;
extern CHAR __boxB_rodata_end;
extern CHAR __boxB_data_start;
extern CHAR __boxB_data_end;
extern CHAR __boxB_data_load_start;
extern CHAR __boxB_data_load_end;
extern CHAR __boxB_bss_start;
extern CHAR __boxB_bss_end;
extern CHAR __boxB_heap_start;
extern CHAR __boxB_heap_end;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
extern const UINT8 __kernel_dynload_text_start;
extern const UINT8 __kernel_dynload_text_size;
extern const UINT8 __kernel_dynload_data_start;
extern const UINT8 __kernel_dynload_data_size;
extern const UINT8 __boxA_dynload_text_start;
extern const UINT8 __boxA_dynload_text_size;
extern const UINT8 __boxA_dynload_data_start;
extern const UINT8 __boxA_dynload_data_size;
extern const UINT8 __boxB_dynload_text_start;
extern const UINT8 __boxB_dynload_text_size;
extern const UINT8 __boxB_dynload_data_start;
extern const UINT8 __boxB_dynload_data_size;
#endif

#define BOOT_VECTOR_TABLE_START     ((UINTPTR)(&__boot_vector_start))
#define BOOT_VECTOR_TABLE_END       ((UINTPTR)(&__boot_vector_end))
#define KERNEL_TEXT_START           ((UINTPTR)(&__text_start))
#define KERNEL_TEXT_END             ((UINTPTR)(&__kernel_text_end))
#define KERNEL_DATA_START           ((UINTPTR)(&__data_start))
#define KERNEL_DATA_END             ((UINTPTR)(&__data_end))
#define KERNEL_BSS_START            ((UINTPTR)(&__bss_start))
#define KERNEL_BSS_END              ((UINTPTR)(&__bss_end))
#define KERNEL_HEAP_START           ((UINTPTR)(&__heap_start))
#define KERNEL_HEAP_END             ((UINTPTR)(&__heap_end))
#define COMMON_TEXT_START           ((UINTPTR)(&__common_text_start))
#define COMMON_TEXT_END             ((UINTPTR)(&__common_text_end))
#define COMMON_RODATA_START         ((UINTPTR)(&__common_rodata_start))
#define COMMON_RODATA_END           ((UINTPTR)(&__common_rodata_end))
#define COMMON_DATA_START           ((UINTPTR)(&__common_data_start))
#define COMMON_DATA_END             ((UINTPTR)(&__common_data_end))
#define COMMON_BSS_START            ((UINTPTR)(&__common_bss_start))
#define COMMON_BSS_END              ((UINTPTR)(&__common_bss_end))
#define USER_READONLY_DATA_START    ((UINTPTR)(&__user_readonly_data_start))
#define USER_READONLY_DATA_END      ((UINTPTR)(&__user_readonly_data_end))
#define USER_READONLY_BSS_START     ((UINTPTR)(&__user_readonly_bss_start))
#define USER_READONLY_BSS_END       ((UINTPTR)(&__user_readonly_bss_end))
#define CCM_START                   ((UINTPTR)(&__ccm_start))
#define CCM_END                     ((UINTPTR)(&__ccm_end))
#define CCM_HEAP_START              ((UINTPTR)(&__ccm_heap_start))
#define CCM_HEAP_END                ((UINTPTR)(&__ccm_heap_end))
#define CCM_HEAP_SIZE               ((UINTPTR)(&__ccm_heap_size))
#define BOX_A_TEXT_START            ((UINTPTR)(&__boxA_text_start))
#define BOX_A_TEXT_END              ((UINTPTR)(&__boxA_text_end))
#define BOX_A_RODATA_START          ((UINTPTR)(&__boxA_rodata_start))
#define BOX_A_RODATA_END            ((UINTPTR)(&__boxA_rodata_end))
#define BOX_A_DATA_START            ((UINTPTR)(&__boxA_data_start))
#define BOX_A_DATA_END              ((UINTPTR)(&__boxA_data_end))
#define BOX_A_DATA_LOAD_START       ((UINTPTR)(&__boxA_data_load_start))
#define BOX_A_DATA_LOAD_END         ((UINTPTR)(&__boxA_data_load_end))
#define BOX_A_BSS_START             ((UINTPTR)(&__boxA_bss_start))
#define BOX_A_BSS_END               ((UINTPTR)(&__boxA_bss_end))
#define BOX_A_HEAP_START            ((UINTPTR)(&__boxA_heap_start))
#define BOX_A_HEAP_END              ((UINTPTR)(&__boxA_heap_end))
#define BOX_B_TEXT_START            ((UINTPTR)(&__boxB_text_start))
#define BOX_B_TEXT_END              ((UINTPTR)(&__boxB_text_end))
#define BOX_B_RODATA_START          ((UINTPTR)(&__boxB_rodata_start))
#define BOX_B_RODATA_END            ((UINTPTR)(&__boxB_rodata_end))
#define BOX_B_DATA_START            ((UINTPTR)(&__boxB_data_start))
#define BOX_B_DATA_END              ((UINTPTR)(&__boxB_data_end))
#define BOX_B_DATA_LOAD_START       ((UINTPTR)(&__boxB_data_load_start))
#define BOX_B_DATA_LOAD_END         ((UINTPTR)(&__boxB_data_load_end))
#define BOX_B_BSS_START             ((UINTPTR)(&__boxB_bss_start))
#define BOX_B_BSS_END               ((UINTPTR)(&__boxB_bss_end))
#define BOX_B_HEAP_START            ((UINTPTR)(&__boxB_heap_start))
#define BOX_B_HEAP_END              ((UINTPTR)(&__boxB_heap_end))

/* Box framework glue (SysMemLayout in boxes_conf.c): the shared "usr" area
 * maps onto COMMON text/rodata/data+bss. */
#define SYS_USR_TEXT_START          COMMON_TEXT_START
#define SYS_USR_TEXT_END            COMMON_TEXT_END
#define SYS_USR_RODATA_START        COMMON_RODATA_START
#define SYS_USR_RODATA_END          COMMON_RODATA_END
#define SYS_USR_DATA_START          COMMON_DATA_START
#define SYS_USR_DATA_END            COMMON_BSS_END

/* Region numbers: R3/R4 are rewritten on box switch. */
#define MPU_REGION_R0_COMMON_TEXT   0
#define MPU_REGION_R1_COMMON_DATA   1
#define MPU_REGION_R2_USER_READONLY 2
#define MPU_REGION_R3_BOX_CODE      3
#define MPU_REGION_R4_BOX_DATA      4

/* RASR = XN(28) | AP(26:24) | C(17) B(16) | SIZE(7:1) | EN(0).
 * Ready-made values for the fixed slots; bases from the *_SLOT macros. */
/* Coverage uses the same MPU region sizes as the stock layout: COMMON_TEXT
 * region 128K covers the measured 96K instrumented use at the new base,
 * box region 32K matches the 32K slots. */
#define MPU_RASR_COMMON_TEXT        0x03020023UL   /* 128K AP=011 RO/RO, executable, WT */
#define MPU_RASR_BOX_CODE           0x0302001DUL   /* 32K  AP=011 RO/RO, executable, WT */
#ifdef LOSCFG_TEST_KERNEL_COVERAGE
#define MPU_RASR_COMMON_DATA        0x1303001BUL   /* 16K  AP=011 RW/RW, XN, WBWA */
#define MPU_RASR_USER_READONLY      0x1203001BUL   /* 16K  AP=010 kernel RW / user RO, XN */
#else
#define MPU_RASR_COMMON_DATA        0x1303001DUL   /* 32K  AP=011 RW/RW, XN, WBWA */
#define MPU_RASR_USER_READONLY      0x1203001DUL   /* 32K  AP=010 kernel RW / user RO, XN */
#endif

#define MPU_RASR_BOX_DATA           0x1303001BUL   /* 16K  AP=011 RW/RW, XN, WBWA */

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
#define DYNLOAD_KERNEL_TEXT_START   ((UINTPTR)(&__kernel_dynload_text_start))
#define DYNLOAD_KERNEL_TEXT_SIZE    ((UINTPTR)(&__kernel_dynload_text_size))
#define DYNLOAD_KERNEL_DATA_START   ((UINTPTR)(&__kernel_dynload_data_start))
#define DYNLOAD_KERNEL_DATA_SIZE    ((UINTPTR)(&__kernel_dynload_data_size))
#define DYNLOAD_BOXA_TEXT_START     ((UINTPTR)(&__boxA_dynload_text_start))
#define DYNLOAD_BOXA_TEXT_SIZE      ((UINTPTR)(&__boxA_dynload_text_size))
#define DYNLOAD_BOXA_DATA_START     ((UINTPTR)(&__boxA_dynload_data_start))
#define DYNLOAD_BOXA_DATA_SIZE      ((UINTPTR)(&__boxA_dynload_data_size))
#define DYNLOAD_BOXB_TEXT_START     ((UINTPTR)(&__boxB_dynload_text_start))
#define DYNLOAD_BOXB_TEXT_SIZE      ((UINTPTR)(&__boxB_dynload_text_size))
#define DYNLOAD_BOXB_DATA_START     ((UINTPTR)(&__boxB_dynload_data_start))
#define DYNLOAD_BOXB_DATA_SIZE      ((UINTPTR)(&__boxB_dynload_data_size))
#endif

#define MPU_CTRL_ENABLE_PRIVDEF     0x5UL          /* ENABLE | PRIVDEFENA */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _MEMMAP_CONFIG_H */
