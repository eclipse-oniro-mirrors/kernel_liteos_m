/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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
 *
 * Cache maintenance interface test suite (the board RISC-V arch/cache.h).
 * Covers: enable/disable-size validation, prefetch validation, full
 * flush/invalidate, by-VA flush/clean/invalidate, by-addr wrappers,
 * alignment-boundary behaviour and zero-size edge cases.
 */

#ifndef _IT_LOS_CACHE_H
#define _IT_LOS_CACHE_H

#include "osTest.h"
#include "arch/cache.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

extern VOID ItLosCache001(VOID);
extern VOID ItLosCache002(VOID);
extern VOID ItLosCache003(VOID);
extern VOID ItLosCache004(VOID);
extern VOID ItLosCache005(VOID);
extern VOID ItLosCache006(VOID);
extern VOID ItLosCache007(VOID);
extern VOID ItLosCache008(VOID);
extern VOID ItLosCache009(VOID);
extern VOID ItLosCache010(VOID);
extern VOID ItLosCache011(VOID);
extern VOID ItLosCache012(VOID);
extern VOID ItLosCache013(VOID);
extern VOID ItLosCache014(VOID);
extern VOID ItLosCache015(VOID);
extern VOID ItLosCache016(VOID);
extern VOID ItLosCache017(VOID);

/* Disable ICache/DCache by writing ICCTL/DCCTL bit0=0.
 * Used in test cases before changing cache size to avoid stale lines
 * and DCache side effects. Platform-specific (RISC-V CSR). */
STATIC INLINE VOID ArchICacheDisable(VOID)
{
    __asm__ __volatile__("csrw %0, zero" :: "i"(ICCTL) : "memory");
}

STATIC INLINE VOID ArchDCacheDisable(VOID)
{
    __asm__ __volatile__("csrw %0, zero" :: "i"(DCCTL) : "memory");
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* _IT_LOS_CACHE_H */
