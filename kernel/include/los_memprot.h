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

#ifndef _LOS_MEMPROT_H
#define _LOS_MEMPROT_H

#include "los_typedef.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#if defined(LOSCFG_BOX) && defined(LOSCFG_KERNEL_DYNLOAD)
#include "los_box_pri.h"      /* BoxDlInfo / DlLoadStatus */

/*
 * dynload protection-region abstraction (isolation design): the dynload core
 * never hardcodes MPU/PMP region numbers, it resolves them through this
 * mapping table filled by the arch layer (board layout may be re-partitioned
 * later). Shared by every arch dynload header; included only under LOSCFG_BOX.
 */
typedef enum {
    CODE = 0,          /* text+rodata combined sub-range of the whole-load block */
    DATA               /* data sub-range */
} DlRegionType;
#define DL_REGION_NUM 2
extern UINT8 g_dlMemProtIdx[DL_REGION_NUM];

/* Alignment rule for a range covering [start, start+len) (cortex-m: 2^n size
 * with the base aligned to it, ARMv7-M RASR encoding; riscv: NAPOT 2^n,
 * minimum 8 bytes). */
extern UINT32 ArchDlRegionAlign(UINTPTR start, UINT32 len, UINTPTR *alignStart, UINT32 *alignSize);

/* protection permission of a dynload region (the arch maps it to MPU/PMP
 * bits): RW = read + write, no execute (data / loading code);
 * RX = read + execute, no write (loaded code) */
typedef enum {
    DL_PERM_RW = 0,
    DL_PERM_RX,
} DlPermType;

/* Program ONE protection region (region selector + start + length +
 * permission); the status-driven code/data decision lives on the kernel
 * side (los_ld_memprot.c). A zero size or an unexpressible 2^n keeps the
 * region disabled - fail-safe instead of a wrongly-sized region. */
extern VOID ArchDlRegionConfig(DlRegionType region, UINTPTR start, UINT32 size, UINT32 perm);
#endif /* LOSCFG_BOX && LOSCFG_KERNEL_DYNLOAD */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _LOS_MEMPROT_H */
