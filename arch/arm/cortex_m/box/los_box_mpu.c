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

#include "los_typedef.h"
#include "soc.h"
#include "los_common_interrupt.h"
#include "los_box_pri.h"
#include "asm/memmap_config.h"
#include "los_perbox_var_pri.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#define OS_SYS_VECTOR_CNT      16
#define SVC_VECTOR_NUM         11

extern VOID OsExcSvcCall(VOID);

/* RASR bit 0 = ENABLE. */
STATIC INLINE VOID MpuRegionSet(UINT32 region, UINTPTR baseAddr, UINT32 rasr)
{
    MPU->RNR = region;
    MPU->RBAR = baseAddr;
    MPU->RASR = rasr;
}

STATIC INLINE VOID MpuRegionDisable(UINT32 region)
{
    MPU->RNR = region;
    MPU->RASR = 0;
}

STATIC const LosBoxCB *g_mpuBoxCB = NULL;

VOID BoxMpuSwitch(const LosBoxCB *boxCB)
{
    if (boxCB == g_mpuBoxCB) {
        return;
    }

    if (boxCB == NULL) {
        MpuRegionDisable(MPU_REGION_R3_BOX_CODE);
        MpuRegionDisable(MPU_REGION_R4_BOX_DATA);
    } else {
        MpuRegionSet(MPU_REGION_R3_BOX_CODE, boxCB->layout[0].boxTextStartAddr,
                     MPU_RASR_BOX_CODE);
        MpuRegionSet(MPU_REGION_R4_BOX_DATA, boxCB->layout[0].boxDataStartAddr,
                     MPU_RASR_BOX_DATA);
    }
    g_curPerBoxData = (boxCB == NULL) ? 0 : boxCB->perboxData;

    __DSB();
    __ISB();

    g_mpuBoxCB = boxCB;
}

VOID MpuLayoutInit(VOID)
{
    HWI_PROC_FUNC *hwiForm = NULL;

    MPU->CTRL = 0;

    MpuRegionSet(MPU_REGION_R0_COMMON_TEXT, COMMON_FLASH_BASE, MPU_RASR_COMMON_TEXT);
    MpuRegionSet(MPU_REGION_R1_COMMON_DATA, COMMON_RAM_BASE, MPU_RASR_COMMON_DATA);
    MpuRegionSet(MPU_REGION_R2_USER_READONLY, USER_READONLY_RAM_BASE, MPU_RASR_USER_READONLY);
    MpuRegionDisable(MPU_REGION_R3_BOX_CODE);
    MpuRegionDisable(MPU_REGION_R4_BOX_DATA);

    __DSB();
    __ISB();
    MPU->CTRL = MPU_CTRL_ENABLE_PRIVDEF;

    SCB->SHCSR |= SCB_SHCSR_MEMFAULTENA_Msk;

    hwiForm = (HWI_PROC_FUNC *)ArchGetHwiFrom();
    hwiForm[SVC_VECTOR_NUM] = (HWI_PROC_FUNC)OsExcSvcCall;
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
