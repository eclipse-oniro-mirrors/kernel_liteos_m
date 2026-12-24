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

#define LOS_BOXA_ID             (0U + (UINT16)LOS_BOX_BASE_ID)
#define LOS_BOXA_STACK_SIZE     0x800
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
extern char __boxA_data_end;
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
#define LOS_BOXB_STACK_SIZE     0x1000
extern UINT8 g_boxbStack[LOS_BOXB_STACK_SIZE];
/* Second user stack + lifecycle helper for the kernel box suite's churn and
 * destroy/restart cases (It_los_box_015/016; see usr_demo/tboxB/boxB_main.c). */
extern UINT8 g_boxbTestStack[LOS_BOXB_STACK_SIZE];
extern void boxBEntry(void);
extern void boxBLifecycleTimerEntry(void);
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
extern char __boxB_data_end;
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
