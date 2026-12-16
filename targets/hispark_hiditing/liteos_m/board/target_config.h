/*
 * Copyright (c) 2026 HiSilicon (Shanghai) Technologies Co., Ltd.
 * Description: HI3322 target config (mirror WS63 target_config.h with #ifndef guards)
 *
 * All LOSCFG_* macros are guarded: kconfig-generated config.h takes precedence.
 * Board-specific (non-kconfig) values are unguarded.
 */

#ifndef _TARGET_CONFIG_H
#define _TARGET_CONFIG_H

#include "stdint.h"
#include "stdbool.h"
#include "soc.h"
#include "los_compiler.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

/*=============================================================================
                    System clock module configuration
=============================================================================*/
#ifndef OS_SYS_CLOCK
#define OS_SYS_CLOCK                        32000000UL
#endif
#ifndef LOSCFG_BASE_CORE_TICK_HW_TIME
#define LOSCFG_BASE_CORE_TICK_HW_TIME        0
#endif
#ifndef LOSCFG_BASE_CORE_TICK_WTIMER
#define LOSCFG_BASE_CORE_TICK_WTIMER        0
#endif
#ifndef LOSCFG_BASE_CORE_TICK_RESPONSE_MAX
#define LOSCFG_BASE_CORE_TICK_RESPONSE_MAX  ((UINT64)-1)
#endif

/*=============================================================================
                    Hardware interrupt configuration
==============================================================================*/


/*=============================================================================
                    Console log level
=============================================================================*/
/* Log levels above PRINT_LEVEL are not printed
 * (0:EMG 1:COMMON 2:ERR 3:WARN 4:INFO 5:DEBUG). The kernel default is DEBUG
 * because LOSCFG_SHELL_LK is on. kernel/extended/perf prints its internal state
 * on every tick from the tick interrupt while sampling, which floods the
 * console and uses most of the CPU time. */
#ifndef PRINT_LEVEL
#define PRINT_LEVEL                         LOG_WARN_LEVEL
#endif

/*=============================================================================
                    Task module configuration
=============================================================================*/
/* XIP flash executes timer callbacks slower than RAM; raise the
 * threshold so periodic callbacks don't flood UART with warnings
 * and starve the test task (swtmr is priority 0). */
/*=============================================================================
                    Memory module configuration
=============================================================================*/
extern UINTPTR g_intheap_begin;
extern UINTPTR g_intheap_size;
#ifndef LOSCFG_SYS_EXTERNAL_HEAP
#define LOSCFG_SYS_EXTERNAL_HEAP                            1
#endif
#ifndef LOSCFG_SYS_HEAP_ADDR
#define LOSCFG_SYS_HEAP_ADDR                                (VOID *)&g_intheap_begin
#endif
#ifndef LOSCFG_SYS_HEAP_SIZE
#define LOSCFG_SYS_HEAP_SIZE                                (UINTPTR)&g_intheap_size
#endif
#ifndef OS_SYS_MEM_NUM
#define OS_SYS_MEM_NUM                                      20
#endif
#ifndef LOSCFG_KERNEL_MEM_SLAB
#define LOSCFG_KERNEL_MEM_SLAB                              0
#endif
#ifndef LOSCFG_MEMORY_BESTFIT
#define LOSCFG_MEMORY_BESTFIT                               1
#endif
/*=============================================================================
                    Exception module configuration
=============================================================================*/

/*=============================================================================
                    Shell module configuration
=============================================================================*/

/*=============================================================================
                                        Initcall mechanism
=============================================================================*/
#define LOSCFG_KERNEL_INITCALL                              1

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif

#endif /* _TARGET_CONFIG_H */
