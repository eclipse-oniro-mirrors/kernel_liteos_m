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

/*
 * Per-board layout (flash/SRAM/CCM slots, MPU RASR values) lives in
 * memmap_stm32f413rg.h / memmap_stm32f407vet6.h. liteos.ld.in includes the
 * same per-board header so the linker MEMORY regions and these macros share
 * one source of truth.
 */
#if defined(LOSCFG_PLATFORM_STM32F413RG)
#include "memmap_stm32f413rg.h"
#elif defined(LOSCFG_PLATFORM_STM32F407VET6)
#include "memmap_stm32f407vet6.h"
#else
#error "stm32f4 memmap: select PLATFORM_STM32F407VET6 or PLATFORM_STM32F413RG"
#endif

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

/* MPU_RASR_* values live in the per-board header next to the region geometry
 * they describe. */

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
