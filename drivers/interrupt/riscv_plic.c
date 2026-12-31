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

/*
 * Generic RISC-V memory-mapped PLIC driver. The register bases and the vector
 * counts come from the board's soc.h; PLIC_PRIO_FIELD_MAX (optional) is the
 * largest value of the source priority field, 7 by default.
 */

#include "los_compiler.h"
#include "soc.h"
#include "los_interrupt.h"
#include "los_hwi_pri.h"
#include "los_arch_interrupt.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#define PLIC_PRIORITY_BYTES         4       /* one priority word per source */
#define PLIC_ENABLE_BITS            32      /* one enable bit per source, 32 per word */
#define PLIC_ENABLE_BYTES           4       /* one enable word per 32 sources */
#define PLIC_ENABLE_WORDS           ((RISCV_PLIC_VECTOR_CNT + PLIC_ENABLE_BITS - 1) / PLIC_ENABLE_BITS)
#define PLIC_CONTEXT_THRESHOLD      0x0     /* threshold register of the context */
#define PLIC_CONTEXT_CLAIM          0x4     /* claim and complete register of the context */

#ifndef PLIC_PRIO_FIELD_MAX
#define PLIC_PRIO_FIELD_MAX         7U
#endif

#define PLIC_HWI_MAX_NUM            (RISCV_SYS_MAX_IRQ + RISCV_PLIC_VECTOR_CNT)

#define PLIC_READ(addr)             (*(volatile UINT32 *)(addr))
#define PLIC_WRITE(addr, value)     (*(volatile UINT32 *)(addr) = (value))

#define PLIC_PRIORITY_ADDR(src)     (PLIC_PRIO_BASE + ((src) * PLIC_PRIORITY_BYTES))
#define PLIC_ENABLE_ADDR(src)       (PLIC_ENABLE_BASE + (((src) / PLIC_ENABLE_BITS) * PLIC_ENABLE_BYTES))
#define PLIC_CLAIM_ADDR             (PLIC_REG_BASE + PLIC_CONTEXT_CLAIM)

/* Core-local interrupt: enabled through mie and not managed by the PLIC. */
STATIC INLINE BOOL PlicIsLocalIrq(UINT32 hwiNum)
{
    return (hwiNum <= RISCV_SYS_MAX_IRQ);
}

STATIC INLINE UINT32 PlicSourceOf(UINT32 hwiNum)
{
    return hwiNum - RISCV_SYS_MAX_IRQ;
}

STATIC INLINE UINT32 PlicEnableMask(UINT32 src)
{
    return 1U << (src % PLIC_ENABLE_BITS);
}

STATIC UINT32 HalIrqUnmask(UINT32 hwiNum)
{
    UINT32 src;

    if (hwiNum >= PLIC_HWI_MAX_NUM) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    if (PlicIsLocalIrq(hwiNum)) {
        SET_CSR(mie, 1U << hwiNum);
        return LOS_OK;
    }
    src = PlicSourceOf(hwiNum);
    PLIC_WRITE(PLIC_ENABLE_ADDR(src), PLIC_READ(PLIC_ENABLE_ADDR(src)) | PlicEnableMask(src));
    return LOS_OK;
}

STATIC UINT32 HalIrqMask(UINT32 hwiNum)
{
    UINT32 src;

    if (hwiNum >= PLIC_HWI_MAX_NUM) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    if (PlicIsLocalIrq(hwiNum)) {
        CLEAR_CSR(mie, 1U << hwiNum);
        return LOS_OK;
    }
    src = PlicSourceOf(hwiNum);
    PLIC_WRITE(PLIC_ENABLE_ADDR(src), PLIC_READ(PLIC_ENABLE_ADDR(src)) & ~PlicEnableMask(src));
    return LOS_OK;
}

/* Complete the PLIC claim; a core-local interrupt has nothing to complete. */
STATIC UINT32 HalIrqClear(UINT32 hwiNum)
{
    if ((hwiNum >= PLIC_HWI_MAX_NUM) || PlicIsLocalIrq(hwiNum)) {
        return LOS_OK;
    }
    PLIC_WRITE(PLIC_CLAIM_ADDR, PlicSourceOf(hwiNum));
    return LOS_OK;
}

/*
 * The PLIC raises a source only when its priority is above the threshold (0
 * after HalIrqInit), and a larger value is a higher priority, so the logical
 * priority is inverted.
 */
#define PLIC_PRIO_TO_HW(prio)       (PLIC_PRIO_FIELD_MAX - (UINT32)(prio))

STATIC UINT32 HalIrqSetPrio(UINT32 hwiNum, UINT16 priority)
{
    if ((hwiNum >= PLIC_HWI_MAX_NUM) || PlicIsLocalIrq(hwiNum)) {
        return LOS_OK;
    }
    if (priority > OS_HWI_PRIO_LOWEST) {
        return LOS_ERRNO_HWI_PRIO_INVALID;
    }
    PLIC_WRITE(PLIC_PRIORITY_ADDR(PlicSourceOf(hwiNum)), PLIC_PRIO_TO_HW(priority));
    return LOS_OK;
}

STATIC UINT32 HalCurIrqGet(VOID)
{
    UINT32 mcause;

    __asm__ volatile("csrr %0, mcause" : "=r"(mcause));
    return mcause & MCAUSE_INT_ID_MASK;
}

STATIC VOID HalIrqInit(VOID)
{
    UINT32 src;
    UINT32 word;

    for (word = 0; word < PLIC_ENABLE_WORDS; word++) {
        PLIC_WRITE(PLIC_ENABLE_BASE + (word * PLIC_ENABLE_BYTES), 0);
    }
    for (src = 0; src < RISCV_PLIC_VECTOR_CNT; src++) {
        PLIC_WRITE(PLIC_PRIORITY_ADDR(src), 0);
    }
    PLIC_WRITE(PLIC_REG_BASE + PLIC_CONTEXT_THRESHOLD, 0);
    (VOID)HalIrqUnmask(RISCV_MACH_EXT_IRQ);
}

__attribute__((section(".interrupt.text"))) STATIC VOID HalIrqHandler(VOID)
{
    UINT32 hwiNum = HalCurIrqGet();
    UINT32 src;

    if (hwiNum >= OS_HWI_MAX_NUM) {
        return;
    }
    if (hwiNum != RISCV_MACH_EXT_IRQ) {
        /* Core-local interrupt: its cause number is its interrupt number. */
        OsIntHandle(hwiNum, &g_hwiHandleForm[hwiNum]);
        return;
    }

    /* Machine external interrupt: claim the highest-priority pending source. */
    src = PLIC_READ(PLIC_CLAIM_ADDR);
    if (src == 0) {
        return;
    }
    hwiNum = src + RISCV_SYS_MAX_IRQ;
    if (src >= RISCV_PLIC_VECTOR_CNT) {
        HalHwiDefaultHandler((VOID *)src);
    } else if (hwiNum < OS_HWI_MAX_NUM) {
        OsIntHandle(hwiNum, &g_hwiHandleForm[hwiNum]);
    }
    /* Complete the claim; the claim is dropped for a source the PLIC does not have. */
    (VOID)HalIrqClear(hwiNum);
}

STATIC UINT32 HalIrqSetPriority(HWI_HANDLE_T hwiNum, HWI_PRIOR_T priority)
{
    return HalIrqSetPrio((UINT32)hwiNum, (UINT16)priority);
}

/* A standard PLIC has no software trigger, so triggerIrq is left NULL. */
STATIC HwiControllerOps g_hwiControllerOps = {
    .clearIrq       = HalIrqClear,
    .enableIrq      = HalIrqUnmask,
    .disableIrq     = HalIrqMask,
    .setIrqPriority = HalIrqSetPriority,
    .getCurIrqNum   = HalCurIrqGet,
    .getHandleForm  = HalGetHandleForm,
    .initIrq        = HalIrqInit,
    .handleIrq      = HalIrqHandler,
};

HwiControllerOps *HwiControllerOpsGet(VOID)
{
    return &g_hwiControllerOps;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
