/*
 * STM32F407VET6 memory layout (512KB flash, 128KB SRAM + 64KB CCM).
 *
 * Shared by asm/memmap_config.h (C) and board/liteos.ld.in (cpp -> ld), so
 * the values are plain integer constants without type/unit suffixes.
 *
 * Normal layout:
 *   Flash: kernel 192K, box slots 32K @0x08030000/0x08038000,
 *          COMMON 256K @0x08040000 (ends at the 512K boundary).
 *   SRAM:  kernel 32K, COMMON 32K @0x20008000, user read-only 32K
 *          @0x20010000, boxes 16K @0x20018000/0x2001C000.
 * Coverage layout (LOSCFG_TEST_KERNEL_COVERAGE): the 512K board cannot host
 * a unified map, so it keeps a dedicated one:
 *   Flash: kernel 320K, box slots 32K @0x08050000/0x08058000,
 *          COMMON 128K @0x08060000.
 *   SRAM:  kernel 64K, COMMON 16K @0x20010000, user read-only 16K @0x20014000,
 *          boxes 16K @0x20018000/0x2001C000.
 * CCM 64KB @0x10000000: kernel only, DMA cannot reach it.
 */

#ifndef _MEMMAP_STM32F407VET6_H
#define _MEMMAP_STM32F407VET6_H

#ifndef LOSCFG_TEST_KERNEL_COVERAGE

/* Flash */
#define KERNEL_FLASH_BASE           0x08000000
#define KERNEL_FLASH_SIZE           0x00030000   /* 192K, no MPU region */
#define BOX_A_CODE_SLOT_BASE        0x08030000   /* 32K,  MPU R3 (dynamic) */
#define BOX_A_CODE_SLOT_SIZE        0x00008000
#define BOX_B_CODE_SLOT_BASE        0x08038000   /* 32K,  MPU R3 (dynamic) */
#define BOX_B_CODE_SLOT_SIZE        0x00008000
#define COMMON_FLASH_BASE           0x08040000   /* 256K, MPU R0 - last region */
#define COMMON_FLASH_SIZE           0x00040000

/* SRAM */
#define KERNEL_RAM_BASE             0x20000000
#define KERNEL_RAM_SIZE             0x00008000   /* 32K,  no MPU region */
#define COMMON_RAM_BASE             0x20008000   /* 32K,  MPU R1 */
#define COMMON_RAM_SIZE             0x00008000
#define USER_READONLY_RAM_BASE      0x20010000   /* 32K,  MPU R2 */
#define USER_READONLY_RAM_SIZE      0x00008000
#define BOX_A_DATA_SLOT_BASE        0x20018000   /* 16K,  MPU R4 (dynamic) */
#define BOX_A_DATA_SLOT_SIZE        0x00004000
#define BOX_B_DATA_SLOT_BASE        0x2001C000   /* 16K,  MPU R4 (dynamic) */
#define BOX_B_DATA_SLOT_SIZE        0x00004000

/* CCM */
#define CCM_RAM_BASE                0x10000000
#define CCM_RAM_SIZE                0x00010000

/* RASR = XN(28) | AP(26:24) | C(17) B(16) | SIZE(7:1) | EN(0). */
#define MPU_RASR_COMMON_TEXT        0x03020023   /* 256K AP=011 RO/RO, executable, WT */
#define MPU_RASR_BOX_CODE           0x0302001D   /* 32K  AP=011 RO/RO, executable, WT */
#define MPU_RASR_COMMON_DATA        0x1303001D   /* 32K  AP=011 RW/RW, XN, WBWA */
#define MPU_RASR_USER_READONLY      0x1203001D   /* 32K  AP=010 kernel RW / user RO, XN */
#define MPU_RASR_BOX_DATA           0x1303001B   /* 16K  AP=011 RW/RW, XN, WBWA */

#else /* LOSCFG_TEST_KERNEL_COVERAGE */

/* Flash */
#define KERNEL_FLASH_BASE           0x08000000
#define KERNEL_FLASH_SIZE           0x00050000   /* 320K, no MPU region */
#define BOX_A_CODE_SLOT_BASE        0x08050000   /* 32K,  MPU R3 (dynamic) */
#define BOX_A_CODE_SLOT_SIZE        0x00008000
#define BOX_B_CODE_SLOT_BASE        0x08058000   /* 32K,  MPU R3 (dynamic) */
#define BOX_B_CODE_SLOT_SIZE        0x00008000
#define COMMON_FLASH_BASE           0x08060000   /* 128K, MPU R0 - last region */
#define COMMON_FLASH_SIZE           0x00020000

/* SRAM */
#define KERNEL_RAM_BASE             0x20000000
#define KERNEL_RAM_SIZE             0x00010000   /* 64K,  no MPU region */
#define COMMON_RAM_BASE             0x20010000   /* 16K,  MPU R1 */
#define COMMON_RAM_SIZE             0x00004000
#define USER_READONLY_RAM_BASE      0x20014000   /* 16K,  MPU R2 */
#define USER_READONLY_RAM_SIZE      0x00004000
#define BOX_A_DATA_SLOT_BASE        0x20018000   /* 16K,  MPU R4 (dynamic) */
#define BOX_A_DATA_SLOT_SIZE        0x00004000
#define BOX_B_DATA_SLOT_BASE        0x2001C000   /* 16K,  MPU R4 (dynamic) */
#define BOX_B_DATA_SLOT_SIZE        0x00004000

/* CCM */
#define CCM_RAM_BASE                0x10000000
#define CCM_RAM_SIZE                0x00010000

/* RASR = XN(28) | AP(26:24) | C(17) B(16) | SIZE(7:1) | EN(0). */
#define MPU_RASR_COMMON_TEXT        0x03020023   /* 256K AP=011 RO/RO, executable, WT */
#define MPU_RASR_BOX_CODE           0x0302001D   /* 32K  AP=011 RO/RO, executable, WT */
#define MPU_RASR_COMMON_DATA        0x1303001B   /* 16K  AP=011 RW/RW, XN, WBWA */
#define MPU_RASR_USER_READONLY      0x1203001B   /* 16K  AP=010 kernel RW / user RO, XN */
#define MPU_RASR_BOX_DATA           0x1303001B   /* 16K  AP=011 RW/RW, XN, WBWA */

#endif /* LOSCFG_TEST_KERNEL_COVERAGE */

#endif /* _MEMMAP_STM32F407VET6_H */
