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
#include "los_hwi.h"
#include "los_debug.h"
#include "los_box_pri.h"
#include "arch/soc_common.h"
#include "los_box_dispatch.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* pmpaddr n = 0x3B0 + n; the cfg byte of entry n is byte (n & 3) of pmpcfg n / 4.
 * The entry index must be a constant: the CSR accessors take an immediate. */
#ifndef PMPADDR0
#define PMPADDR0                       0x3B0
#endif

#define BOX_PMP_CFG_WRITE(entry, cfg)                                                     \
    do {                                                                                  \
        UINT32 shift = ((entry) & 0x3U) << 3;                                             \
        UINT32 cfgVal = READ_CUSTOM_CSR(PMPCFG0 + (entry) / 4);                           \
        cfgVal = (cfgVal & ~(0xFFU << shift)) | ((UINT32)(cfg) << shift);                 \
        WRITE_CUSTOM_CSR(PMPCFG0 + (entry) / 4, cfgVal);                                  \
    } while (0)

#define BOX_PMP_ADDR_WRITE(entry, addr)   WRITE_CUSTOM_CSR(PMPADDR0 + (entry), (addr))

/* Program entry over [base, end) as a NAPOT region with cfg byte cfg, or park
 * it (OFF) when the range is not a legal NAPOT region. */
#define BOX_PMP_ENTRY_SET(entry, base, end, cfg, name)                                            \
    do {                                                                                          \
        UINT32 base_ = (UINT32)(base);                                                            \
        UINT32 size_ = (UINT32)(end) - base_;                                                     \
        if ((size_ != 0) && BoxRegionIsNapot(base_, size_)) {                                     \
            BOX_PMP_ADDR_WRITE(entry, ((((size_ >> 1) - 1U) | base_) >> PMPADDR_ALIGN_BIT));      \
            BOX_PMP_CFG_WRITE(entry, (cfg) | PMP_CFG_NAPOT);                                      \
        } else {                                                                                  \
            if (size_ != 0) {                                                                     \
                PRINT_ERR("%s: box %s region [0x%x, 0x%x) is not a NAPOT range, entry %u left off\n", \
                          __FUNCTION__, name, base_, (UINT32)(end), (UINT32)(entry));             \
            }                                                                                     \
            BOX_PMP_CFG_WRITE(entry, PMP_CFG_OFF);                                                \
        }                                                                                         \
    } while (0)

#define BOX_PMP_ENTRY_CLEAR(entry)   BOX_PMP_CFG_WRITE(entry, PMP_CFG_OFF)

STATIC INLINE BOOL BoxRegionIsNapot(UINT32 base, UINT32 size)
{
    return (size != 0) && ((size & (size - 1U)) == 0) && ((base & (size - 1U)) == 0);
}

LITE_OS_SEC_TEXT VOID BoxMpuSwitch(const LosBoxCB *boxCB)
{
    UINT32 intSave = LOS_IntLock();
    if (boxCB == NULL) {
        BOX_PMP_ENTRY_CLEAR(BOX_PMP_TEXT_ENTRY);
        BOX_PMP_ENTRY_CLEAR(BOX_PMP_RODATA_ENTRY);
        BOX_PMP_ENTRY_CLEAR(BOX_PMP_DATA_ENTRY);
    } else {
        /* Text slot: lower half code, upper half rodata (same split as the asm
         * BOX_TEXT_ENABLE / BOX_RODATA_ENABLE). */
        UINT32 textStart = (UINT32)boxCB->layout[0].boxTextStartAddr;
        UINT32 textEnd = (UINT32)boxCB->layout[0].boxTextEndAddr;
        UINT32 half = (textEnd - textStart) / 2U;

        BOX_PMP_ENTRY_SET(BOX_PMP_TEXT_ENTRY, textStart, textStart + half, BOX_PMP_TEXT_CFG, "text");
        BOX_PMP_ENTRY_SET(BOX_PMP_RODATA_ENTRY, textStart + half, textEnd, BOX_PMP_RODATA_CFG, "rodata");
        BOX_PMP_ENTRY_SET(BOX_PMP_DATA_ENTRY, (UINT32)boxCB->layout[0].boxDataStartAddr,
                          (UINT32)boxCB->layout[0].boxDataEndAddr, BOX_PMP_DATA_CFG, "data");
    }
    LOS_IntRestore(intSave);
}

LITE_OS_SEC_TEXT_INIT VOID MpuLayoutInit(VOID)
{
    UINT32 intSave = LOS_IntLock();
    BOX_PMP_ENTRY_CLEAR(BOX_PMP_TEXT_ENTRY);
    BOX_PMP_ENTRY_CLEAR(BOX_PMP_RODATA_ENTRY);
    BOX_PMP_ENTRY_CLEAR(BOX_PMP_DATA_ENTRY);
    LOS_IntRestore(intSave);
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
