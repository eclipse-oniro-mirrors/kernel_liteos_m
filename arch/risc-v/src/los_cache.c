/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Description: RISC-V (LinxCore131/170) I/D-cache maintenance source.
 *
 * Unified implementation for LinxCore131 and LinxCore170.
 * Both cores share the same custom CSR space (0x7C0..0x7C7), alignment
 * helpers, and boundary-writeback logic. All multi-step maintenance
 * (DCacheOperate, ICacheFlushByVa, PrefetchEnable, full-cache Flush/Invalid)
 * uniformly uses LOS_IntLock/LOS_IntRestore for safety.
 *
 * Enable: always provides LinxM + NonLinxM symbols; the inline wrapper
 * in cache.h selects LinxM (170) or NonLinxM (131) via LOSCFG_ARCH_LINX_M.
 * Full-invalidate: always provides Invalid (with IntLock) + InvAll (without);
 * ArchDCacheInvalidate is kept as a compatibility alias for InvAll.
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

#include "arch/cache.h"
#include "los_toolchain.h"
#include "los_builddef.h"
#include "los_interrupt.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

STATIC INLINE UINTPTR CacheAddrAlignDown(UINTPTR addr)
{
    return addr & ~((UINTPTR)(CACHE_LINE_SIZE - 1));
}

STATIC INLINE UINTPTR CacheAddrAlignUp(UINTPTR addr)
{
    if (addr > (UINTPTR)(~(UINTPTR)(CACHE_LINE_SIZE - 1))) {
        return CacheAddrAlignDown(addr);
    }
    return CacheAddrAlignDown(addr + (CACHE_LINE_SIZE - 1));
}

LITE_OS_SEC_TEXT_MINOR STATIC VOID DCacheOperate(UINTPTR baseAddr, UINT32 size, UINT32 op)
{
    UINTPTR alignedBase = CacheAddrAlignDown(baseAddr);
    UINTPTR end = CacheAddrAlignUp(alignedBase + size);
    UINTPTR addr;
    for (addr = alignedBase; addr < end; addr += CACHE_LINE_SIZE) {
        UINT32 intSave = LOS_IntLock();
        __asm__ __volatile__("csrw %0, %1" :: "i"(DCINCVA), "r"(addr) : "memory");
        __asm__ __volatile__("csrw %0, %1" :: "i"(DCMAINT), "r"(op) : "memory");
        __asm__ __volatile__("fence" ::: "memory");
        LOS_IntRestore(intSave);
    }
}

/* ---- Enable: LinxM (fixed config) + NonLinxM (bext validation) ---- */

LITE_OS_SEC_TEXT UINT32 ArchICacheEnableLinxM(CacheSize icclSize)
{
    (VOID)icclSize;
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("fence" ::: "memory");
    __asm__ __volatile__("csrw %0, %1" :: "i"(ICCTL), "r"((UINTPTR)ICCTL_ENABLE) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 ArchICacheEnableNonLinxM(CacheSize icclSize)
{
    if (((UINT32)icclSize & ~CACHE_SIZE_LOW_MASK) != 0) {
        return LOS_NOK;
    }
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("fence" ::: "memory");
    __asm__ __volatile__("csrw %0, %1" :: "i"(ICCTL), "r"((UINTPTR)icclSize | ICCTL_ENABLE) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 ArchDCacheEnableLinxM(CacheSize dcclSize)
{
    (VOID)dcclSize;
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("fence" ::: "memory");
    __asm__ __volatile__("csrw %0, %1" :: "i"(DCCTL), "r"((UINTPTR)DCCTL_ENABLE) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 ArchDCacheEnableNonLinxM(CacheSize dcclSize)
{
    if (((UINT32)dcclSize & ~CACHE_SIZE_LOW_MASK) != 0) {
        return LOS_NOK;
    }
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("fence" ::: "memory");
    __asm__ __volatile__("csrw %0, %1" :: "i"(DCCTL), "r"((UINTPTR)dcclSize | DCCTL_ENABLE) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
    return LOS_OK;
}

/* Public wrapper: selects LinxM or NonLinxM at compile time. */
LITE_OS_SEC_TEXT UINT32 ArchICacheEnable(CacheSize icclSize)
{
#ifdef LOSCFG_ARCH_LINX_M
    return ArchICacheEnableLinxM(icclSize);
#else
    return ArchICacheEnableNonLinxM(icclSize);
#endif
}

LITE_OS_SEC_TEXT UINT32 ArchDCacheEnable(CacheSize dcclSize)
{
#ifdef LOSCFG_ARCH_LINX_M
    return ArchDCacheEnableLinxM(dcclSize);
#else
    return ArchDCacheEnableNonLinxM(dcclSize);
#endif
}

/* ---- PrefetchEnable (unified: IntLock + fence) ---- */
LITE_OS_SEC_TEXT UINT32 ArchICachePrefetchEnable(CachePrefLines iclValue)
{
    if (iclValue > CACHE_PREF_8_LINES) {
        return LOS_NOK;
    }
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("csrw %0, %1" :: "i"(APREFI),
                         "r"((UINTPTR)iclValue << APREFI_ICL_SHIFT | IAPEN) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
    return LOS_OK;
}

LITE_OS_SEC_TEXT UINT32 ArchDCachePrefetchEnable(CachePrefLines iclValue, CachePrefLines sclValue)
{
    if (iclValue > CACHE_PREF_8_LINES || sclValue > CACHE_PREF_8_LINES) {
        return LOS_NOK;
    }
    UINTPTR cfg = ((UINTPTR)sclValue << APREFD_SCL_SHIFT) |
                  ((UINTPTR)iclValue << APREFD_ICL_SHIFT) | IAPEN | SAPEN;
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("csrw %0, %1" :: "i"(APREFD), "r"(cfg) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
    return LOS_OK;
}

/* ---- ByVa (unified: IntLock per line) ---- */
LITE_OS_SEC_TEXT VOID ArchDCacheFlushByVa(UINTPTR baseAddr, UINT32 size)
{
    DCacheOperate(baseAddr, size, DCACHE_FLUSH_BY_VA);
}

LITE_OS_SEC_TEXT VOID ArchDCacheCleanByVa(UINTPTR baseAddr, UINT32 size)
{
    DCacheOperate(baseAddr, size, DCACHE_CLEAN_BY_VA);
}

LITE_OS_SEC_TEXT VOID ArchICacheFlushByVa(UINTPTR baseAddr, UINT32 size)
{
    UINTPTR alignedBase = CacheAddrAlignDown(baseAddr);
    UINTPTR end = CacheAddrAlignUp(alignedBase + size);
    UINTPTR addr;
    for (addr = alignedBase; addr < end; addr += CACHE_LINE_SIZE) {
        UINT32 intSave = LOS_IntLock();
        __asm__ __volatile__("csrw %0, %1" :: "i"(ICINCVA), "r"(addr) : "memory");
        __asm__ __volatile__("csrw %0, %1" :: "i"(ICMAINT), "r"((UINTPTR)ICACHE_BY_VA) : "memory");
        __asm__ __volatile__("fence" ::: "memory");
        LOS_IntRestore(intSave);
    }
}

LITE_OS_SEC_TEXT VOID ArchDCacheInvByVa(UINTPTR baseAddr, UINT32 size)
{
    UINTPTR alignedBase = CacheAddrAlignDown(baseAddr);
    UINTPTR endUnaligned = baseAddr + size;
    UINTPTR endAligned = CacheAddrAlignDown(endUnaligned);
    if (baseAddr != alignedBase) {
        DCacheOperate(alignedBase, CACHE_LINE_SIZE, DCACHE_CLEAN_BY_VA);
    }
    if (endUnaligned != endAligned) {
        DCacheOperate(endAligned, CACHE_LINE_SIZE, DCACHE_CLEAN_BY_VA);
    }
    DCacheOperate(baseAddr, size, DCACHE_INV_BY_VA);
}

/* ---- ByAddr (unified: delegate to ByVa) ---- */
LITE_OS_SEC_TEXT VOID ArchICacheFlushByAddr(UINTPTR startAddr, UINTPTR endAddr)
{
    UINTPTR alignedStart = CacheAddrAlignDown(startAddr);
    UINTPTR alignedEnd = CacheAddrAlignUp(endAddr);
    ArchICacheFlushByVa(alignedStart, (UINT32)(alignedEnd - alignedStart));
}

LITE_OS_SEC_TEXT VOID ArchDCacheFlushByAddr(UINTPTR startAddr, UINTPTR endAddr)
{
    UINTPTR alignedStart = CacheAddrAlignDown(startAddr);
    UINTPTR alignedEnd = CacheAddrAlignUp(endAddr);
    ArchDCacheFlushByVa(alignedStart, (UINT32)(alignedEnd - alignedStart));
}

LITE_OS_SEC_TEXT VOID ArchDCacheCleanByAddr(UINTPTR startAddr, UINTPTR endAddr)
{
    UINTPTR alignedStart = CacheAddrAlignDown(startAddr);
    UINTPTR alignedEnd = CacheAddrAlignUp(endAddr);
    ArchDCacheCleanByVa(alignedStart, (UINT32)(alignedEnd - alignedStart));
}

LITE_OS_SEC_TEXT VOID ArchDCacheInvByAddr(UINTPTR startAddr, UINTPTR endAddr)
{
    UINTPTR alignedStart = CacheAddrAlignDown(startAddr);
    UINTPTR alignedEnd = CacheAddrAlignUp(endAddr);
    ArchDCacheInvByVa(alignedStart, (UINT32)(alignedEnd - alignedStart));
}

/* ---- Full-cache (unified: Invalid with IntLock, InvAll without) ---- */
LITE_OS_SEC_TEXT VOID ArchICacheFlush(VOID)
{
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("fence" ::: "memory");
    __asm__ __volatile__("csrw %0, %1" :: "i"(ICMAINT), "r"((UINTPTR)ICACHE_BY_ALL) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
}

LITE_OS_SEC_TEXT VOID ArchDCacheFlush(VOID)
{
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("fence" ::: "memory");
    __asm__ __volatile__("csrw %0, %1" :: "i"(DCMAINT), "r"((UINTPTR)DCACHE_FLUSH_ALL) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
}

LITE_OS_SEC_TEXT VOID ArchICacheInvalid(VOID)
{
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("fence" ::: "memory");
    __asm__ __volatile__("csrw %0, %1" :: "i"(ICMAINT), "r"((UINTPTR)ICACHE_BY_ALL) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
}

LITE_OS_SEC_TEXT VOID ArchICacheInvAll(VOID)
{
    __asm__ __volatile__("csrw %0, %1" :: "i"(ICMAINT), "r"((UINTPTR)ICACHE_BY_ALL) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
}

LITE_OS_SEC_TEXT VOID ArchDCacheInvalid(VOID)
{
    UINT32 intSave = LOS_IntLock();
    __asm__ __volatile__("fence" ::: "memory");
    __asm__ __volatile__("csrw %0, %1" :: "i"(DCMAINT), "r"((UINTPTR)DCACHE_INV_BY_ALL) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
    LOS_IntRestore(intSave);
}

LITE_OS_SEC_TEXT VOID ArchDCacheInvAll(VOID)
{
    __asm__ __volatile__("csrw %0, %1" :: "i"(DCMAINT), "r"((UINTPTR)DCACHE_INV_BY_ALL) : "memory");
    __asm__ __volatile__("fence" ::: "memory");
}

/* Compatibility alias: ArchDCacheInvalidate = ArchDCacheInvAll (no IntLock) */
LITE_OS_SEC_TEXT VOID ArchDCacheInvalidate(VOID)
{
    ArchDCacheInvAll();
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
