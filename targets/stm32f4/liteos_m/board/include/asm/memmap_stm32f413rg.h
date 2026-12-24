/*
 * STM32F413RG memory layout (1MB flash, 256KB SRAM + 64KB CCM).
 *
 * Shared by asm/memmap_config.h (C) and board/liteos.ld.in (cpp -> ld), so
 * the values are plain integer constants without type/unit suffixes.
 *
 * One layout serves both normal and coverage (LOSCFG_TEST_KERNEL_COVERAGE)
 * builds: the kernel slot holds the instrumented kernel, COMMON holds the
 * full test suite's user code, and the SRAM slots cover gcov counters plus
 * the 32K user read-only area.
 *
 * Flash:
 *   0x08000000  kernel code + load images   320K  no MPU region
 *   0x08050000  box A code slot (R3)         32K
 *   0x08058000  box B code slot (R3)         32K
 *   0x08060000  reserved gap                128K
 *   0x08080000  common code (R0)            512K  (512K-aligned for MPU)
 * SRAM (0x20000000):
 *   0x20000000  kernel RAM                   96K  no MPU region
 *   0x20018000  common data (R1)             16K  AP=011 RW/RW
 *   0x20020000  user read-only (R2)          32K  AP=010 kernel RW/user RO
 *   0x20028000  box A data slot (R4)         16K
 *   0x2002C000  box B data slot (R4)         16K
 * CCM 64KB @0x10000000: kernel only, DMA cannot reach it.
 */

#ifndef _MEMMAP_STM32F413RG_H
#define _MEMMAP_STM32F413RG_H

/* Flash */
#define KERNEL_FLASH_BASE           0x08000000
#define KERNEL_FLASH_SIZE           0x00050000   /* 320K, no MPU region */
#define BOX_A_CODE_SLOT_BASE        0x08050000   /* 32K,  MPU R3 (dynamic) */
#define BOX_A_CODE_SLOT_SIZE        0x00008000
#define BOX_B_CODE_SLOT_BASE        0x08058000   /* 32K,  MPU R3 (dynamic) */
#define BOX_B_CODE_SLOT_SIZE        0x00008000
#define COMMON_FLASH_BASE           0x08080000   /* 512K, MPU R0 - last region */
#define COMMON_FLASH_SIZE           0x00080000

/* SRAM */
#define KERNEL_RAM_BASE             0x20000000
#define KERNEL_RAM_SIZE             0x00018000   /* 96K,  no MPU region */
#define COMMON_RAM_BASE             0x20018000   /* 16K,  MPU R1 */
#define COMMON_RAM_SIZE             0x00004000
#define USER_READONLY_RAM_BASE      0x20020000   /* 32K,  MPU R2 */
#define USER_READONLY_RAM_SIZE      0x00008000
#define BOX_A_DATA_SLOT_BASE        0x20028000   /* 16K,  MPU R4 (dynamic) */
#define BOX_A_DATA_SLOT_SIZE        0x00004000
#define BOX_B_DATA_SLOT_BASE        0x2002C000   /* 16K,  MPU R4 (dynamic) */
#define BOX_B_DATA_SLOT_SIZE        0x00004000

/* CCM */
#define CCM_RAM_BASE                0x10000000
#define CCM_RAM_SIZE                0x00010000

/* RASR = XN(28) | AP(26:24) | C(17) B(16) | SIZE(7:1) | EN(0); the region
 * size is 2^(SIZE+1). Region bases match the region sizes. */
#define MPU_RASR_COMMON_TEXT        0x03020025   /* 512K AP=011 RO/RO, executable, WT */
#define MPU_RASR_BOX_CODE           0x0302001D   /* 32K  AP=011 RO/RO, executable, WT */
#define MPU_RASR_COMMON_DATA        0x1303001B   /* 16K  AP=011 RW/RW, XN, WBWA */
#define MPU_RASR_USER_READONLY      0x1203001D   /* 32K  AP=010 kernel RW / user RO, XN */
#define MPU_RASR_BOX_DATA           0x1303001B   /* 16K  AP=011 RW/RW, XN, WBWA */

#endif /* _MEMMAP_STM32F413RG_H */
