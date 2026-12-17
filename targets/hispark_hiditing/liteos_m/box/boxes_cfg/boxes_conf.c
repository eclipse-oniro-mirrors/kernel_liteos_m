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
 * Board box table for hispark_hiditing (HI3322): the shared user-world memory
 * layout (COMMON flash/RAM + user read-only window) and the two demo boxes.
 * The userBoxArr initializers come from boxes_auto.cfg; the layout symbols
 * from board.ld.in (.COMMON_TEXT / .COMMON_DATA / .COMMON_BSS /
 * .USER_READONLY_DATA).
 */

#include "boxes_conf.h"
#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event_sid.h"       /* LosEventCB (resource-pool externs, first) */
#endif
#include "boxes_res_conf.h"
#include "los_box_pri.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr.h"           /* LosSwtmrCB types via the public header */
#include "los_swtmr_usr_pri.h"
#endif

#ifdef LOSCFG_KERNEL_TEST
/* UTS test-build box entries: boxTestEntry runs the boxA usr phase,
 * boxBTestEntry runs the boxB heap suite. Declared here because
 * boxes_auto.cfg (included below) references them. */
extern VOID boxTestEntry(VOID);
extern VOID boxBTestEntry(VOID);
#endif

/* board.ld.in (BOX layout) */
extern CHAR __common_text_start;
extern CHAR __common_text_end;
extern CHAR __common_rodata_start;
extern CHAR __common_rodata_end;
extern CHAR __common_data_start;
extern CHAR __common_data_end;
extern CHAR __common_bss_start;
extern CHAR __common_bss_end;

#define COMMON_TEXT_START           ((UINTPTR)(&__common_text_start))
#define COMMON_TEXT_END             ((UINTPTR)(&__common_text_end))
#define COMMON_RODATA_START         ((UINTPTR)(&__common_rodata_start))
#define COMMON_RODATA_END           ((UINTPTR)(&__common_rodata_end))
#define COMMON_DATA_START           ((UINTPTR)(&__common_data_start))
#define COMMON_DATA_END             ((UINTPTR)(&__common_data_end))
#define COMMON_BSS_END              ((UINTPTR)(&__common_bss_end))

/* Box framework glue (SysMemLayout): the shared "usr" area maps onto the
 * COMMON text/rodata/data+bss window. */
#define SYS_USR_TEXT_START          COMMON_TEXT_START
#define SYS_USR_TEXT_END            COMMON_TEXT_END
#define SYS_USR_RODATA_START        COMMON_RODATA_START
#define SYS_USR_RODATA_END          COMMON_RODATA_END
#define SYS_USR_DATA_START          COMMON_DATA_START
#define SYS_USR_DATA_END            COMMON_BSS_END

SysMemLayout g_sysMemLayoutArr[OS_BOX_MEM_LAYOUT_NUM] = {
    {
        .sysUsrTextStartAddr = SYS_USR_TEXT_START,
        .sysUsrTextEndAddr = SYS_USR_TEXT_END,
        .sysUsrRodataStartAddr = SYS_USR_RODATA_START,
        .sysUsrRodataEndAddr = SYS_USR_RODATA_END,
        .sysUsrDataStartAddr = SYS_USR_DATA_START,
        .sysUsrDataEndAddr = SYS_USR_DATA_END
    }
};

LosBoxCB g_userBoxCBArr[LOSCFG_BASE_BOX_MAX_LIMIT] = {

#include "boxes_auto.cfg"
};
