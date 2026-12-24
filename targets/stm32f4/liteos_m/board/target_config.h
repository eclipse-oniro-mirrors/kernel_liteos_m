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


#include "soc.h"
#include "stdbool.h"

#ifndef _TARGET_CONFIG_H
#define _TARGET_CONFIG_H

/* HSI 16MHz reset default, no PLL setup in this demo */
#define OS_SYS_CLOCK                                        SYSCLK_FREQ
#define LOSCFG_BASE_CORE_TICK_HW_TIME                       0
#define LOSCFG_BASE_CORE_TICK_WTIMER                        0
#define LOSCFG_BASE_CORE_TICK_RESPONSE_MAX                  0xFFFFFFUL

#define LOSCFG_PLATFORM_HWI                                 1
#define LOSCFG_USE_SYSTEM_DEFINED_INTERRUPT                 1
#define LOSCFG_PLATFORM_HWI_LIMIT                           128
#define LOSCFG_BASE_CORE_EXC_TSK_SWITCH                     1

#define LOSCFG_BASE_CORE_SWTMR                              1
#define LOSCFG_BASE_CORE_SWTMR_ALIGN                        1
#define LOSCFG_BASE_CORE_SWTMR_IN_ISR                       1

/* Kernel heap placement: board-local build switch, deliberately NOT a
 * LOSCFG_* symbol (it is a wiring choice of THIS board, not part of the
 * kernel config surface, so it stays out of the .config/Kconfig plumbing).
 * Override from the build command line with -DBOARD_KERNEL_HEAP_IN_CCM=0.
 *
 *   1 (default) CCM 64K @0x10000000: CPU-only, DMA-unreachable and outside
 *               every MPU region the usr world can name, so the heap costs no
 *               COMMON-region concession. Real board.
 *   0           legacy KERNEL_RAM tail (__heap_start/__heap_size, ~10K on this
 *               board - not enough for the task-heavy test images), kept for
 *               simulator models that have no CCM mapping (netduinoplus2 would
 *               hard-lockup on an unmapped 0x10000000 access).
 *
 * The CCM size comes from an address difference: a section-internal
 * assignment yields a section-relative symbol whose "&" is its address, not
 * value. */
#ifndef BOARD_KERNEL_HEAP_IN_CCM
#define BOARD_KERNEL_HEAP_IN_CCM                            1
#endif

#define LOSCFG_SYS_EXTERNAL_HEAP                            1
#if (BOARD_KERNEL_HEAP_IN_CCM != 0)
extern unsigned char __ccm_heap_start;
extern unsigned char __ccm_heap_end;
#define LOSCFG_SYS_HEAP_ADDR                                (void *)&__ccm_heap_start
#define LOSCFG_SYS_HEAP_SIZE                                ((unsigned int)(&__ccm_heap_end - &__ccm_heap_start))
#else
extern unsigned int __heap_start;
extern unsigned int __heap_size;
#define LOSCFG_SYS_HEAP_ADDR                                (void *)&__heap_start
#define LOSCFG_SYS_HEAP_SIZE                                (unsigned int)&__heap_size
#endif

#define OS_SYS_MEM_NUM                                      20
#define LOSCFG_MEMORY_BESTFIT                               1

#define LOSCFG_KERNEL_PRINTF                                1

#define LOS_KERNEL_TEST_NOT_SMOKE                           0

#define LOSCFG_KERNEL_INITCALL                              1

#endif /* _TARGET_CONFIG_H */
