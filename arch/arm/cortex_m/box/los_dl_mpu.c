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
#include "los_ld_elflib.h"
#include "arch/dynload.h"

__attribute__((weak)) UINT32 ArchDynloadPrepare(VOID)
{
    return LOS_OK;
}

#if defined(LOSCFG_BOX) && defined(LOSCFG_KERNEL_DYNLOAD)
#define DL_MPU_REGION_CODE    3U
#define DL_MPU_REGION_DATA    7U

UINT8 g_dlMemProtIdx[DL_REGION_NUM] = {
    DL_MPU_REGION_CODE,
    DL_MPU_REGION_DATA,
};

/* RASR = XN(28) | AP(26:24) | TEX(21:19) S(18) C(17) B(16) | SIZE(5:1) | EN(0) */
#define DL_RASR_AP_RO_RO          (0x6UL << 24)
#define DL_RASR_AP_RW_RW          (0x3UL << 24)
#define DL_RASR_XN                (0x1UL << 28)
#define DL_RASR_C_WT              (0x1UL << 17)
#define DL_RASR_CB_WBWA           ((0x1UL << 17) | (0x1UL << 16))
#define DL_RASR_ENABLE            (0x1UL)

#define DL_RASR_TEXT_RX           (DL_RASR_AP_RO_RO | DL_RASR_C_WT)
#define DL_RASR_RW_XN             (DL_RASR_AP_RW_RW | DL_RASR_XN | DL_RASR_CB_WBWA)

STATIC UINT32 MpuRegionSizeRasr(UINT32 size)
{
    UINT32 exp;

    if ((size < 32U) || ((size & (size - 1U)) != 0U)) {
        return 0;
    }
    exp = 31U - (UINT32)__CLZ(size);
    return (exp - 1U) << 1U;
}

VOID ArchDlRegionConfig(DlRegionType region, UINTPTR start, UINT32 size, UINT32 perm)
{
    UINT32 sizeRasr = MpuRegionSizeRasr(size);
    UINT32 rasr = 0U;

    if (sizeRasr != 0U) {
        UINT32 attr = (perm == DL_PERM_RX) ? DL_RASR_TEXT_RX : DL_RASR_RW_XN;
        rasr = attr | sizeRasr | DL_RASR_ENABLE;
    }
    MPU->RNR = g_dlMemProtIdx[region];
    MPU->RBAR = start;
    MPU->RASR = rasr;
    __DSB();
    __ISB();
}

UINT32 ArchDlRegionAlign(UINTPTR start, UINT32 len, UINTPTR *alignStart, UINT32 *alignSize)
{
    UINT32 size = 32U;

    if ((len == 0U) || (alignStart == NULL) || (alignSize == NULL)) {
        return LOS_ERRNO_LD_INVALID_ARG;
    }
    while (size < len) {
        size <<= 1U;
    }
    if ((start % size) != 0U) {
        return LOS_NOK;
    }
    *alignStart = start;
    *alignSize = size;
    return LOS_OK;
}

#endif /* LOSCFG_BOX && LOSCFG_KERNEL_DYNLOAD */
