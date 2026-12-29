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

#include "los_interrupt.h"
#include "los_hwi_pri.h"
#include "los_arch_interrupt.h"

#define PLIC_CSR_MIE                    0x304   /* machine interrupt-enable */
#define PLIC_CSR_MCAUSE                 0x342   /* machine cause */
#define PLIC_CSR_LOCIEN0               0xBE0   /* external group 0 enable: vectors 32..63 */
#define PLIC_CSR_LOCIEN1               0xBE1   /* external group 1 enable: vectors 64..95 */
#define PLIC_CSR_LOCIPCLR              0xBF0   /* clear-pending: write the vector number */
#define PLIC_CSR_LOCIPRI(n)            (0xBC0 + (n))   /* priority registers, n = 0..15 */

#define PLIC_VECTOR_MAX                96      /* valid vectors 0..95 */
#define PLIC_LOCAL_VECTOR_CNT          32      /* 0..31: mie/mip bits */
#define PLIC_PRIO_VECTOR_BASE          26      /* vectors >= 26 have a LOCIPRI field */
#define PLIC_PRIO_LEVELS               7       /* logical priorities 0..6 */
#define PLIC_LOCIPRI_PER_REG           8U      /* vectors per priority register */
#define PLIC_LOCIPRI_FIELD_BITS        4       /* bits per vector priority field */
#define PLIC_LOCIPRI_FIELD_MASK        0xFU
#define PLIC_MCAUSE_ID_MASK            0xFFU   /* interrupt id = mcause & 0xFF */

/* CSR accessors (the csr operand must be an immediate) */
#define PLIC_CSR_READ(csr)             ({ UINT32 v_; __asm__ volatile("csrr %0, %1" : "=r"(v_) : "i"(csr)); v_; })
#define PLIC_CSR_SET(csr, mask)        ({ __asm__ volatile("csrs %0, %1" :: "i"(csr), "rK"(mask) : "memory"); })
#define PLIC_CSR_CLEAR(csr, mask)      ({ __asm__ volatile("csrc %0, %1" :: "i"(csr), "rK"(mask) : "memory"); })
#define PLIC_CSR_WRITE(csr, val)       ({ __asm__ volatile("csrw %0, %1" :: "i"(csr), "rK"(val) : "memory"); })
#define PLIC_FENCE()                   ({ __asm__ volatile("fence" ::: "memory"); })

/* Exported for the SDK's prebuilt libconsole.a, which calls them by name. */
UINT32 HalIrqUnmask(UINT32 hwiNum)
{
    if (hwiNum >= PLIC_VECTOR_MAX) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    if (hwiNum < PLIC_LOCAL_VECTOR_CNT) {
        PLIC_CSR_SET(PLIC_CSR_MIE, 1U << hwiNum);
    } else if (hwiNum < (PLIC_LOCAL_VECTOR_CNT + 32)) {
        PLIC_CSR_SET(PLIC_CSR_LOCIEN0, 1U << (hwiNum - PLIC_LOCAL_VECTOR_CNT));
    } else {
        PLIC_CSR_SET(PLIC_CSR_LOCIEN1, 1U << (hwiNum - PLIC_LOCAL_VECTOR_CNT - 32));
    }
    return LOS_OK;
}

UINT32 HalIrqMask(UINT32 hwiNum)
{
    if (hwiNum >= PLIC_VECTOR_MAX) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    if (hwiNum < PLIC_LOCAL_VECTOR_CNT) {
        PLIC_CSR_CLEAR(PLIC_CSR_MIE, 1U << hwiNum);
    } else if (hwiNum < (PLIC_LOCAL_VECTOR_CNT + 32)) {
        PLIC_CSR_CLEAR(PLIC_CSR_LOCIEN0, 1U << (hwiNum - PLIC_LOCAL_VECTOR_CNT));
    } else {
        PLIC_CSR_CLEAR(PLIC_CSR_LOCIEN1, 1U << (hwiNum - PLIC_LOCAL_VECTOR_CNT - 32));
    }
    return LOS_OK;
}

STATIC UINT32 HalIrqClear(UINT32 hwiNum)
{
    if (hwiNum >= PLIC_VECTOR_MAX) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    PLIC_CSR_WRITE(PLIC_CSR_LOCIPCLR, hwiNum);
    PLIC_FENCE();
    return LOS_OK;
}

/* Logical priority (0..6) to hardware field value (7 - prio). */
#define PLIC_PRIO_TO_HW(prio)         ((UINT32)(PLIC_PRIO_LEVELS - (prio)))

/* The LOCIPRI registers are separate CSRs, so access goes through a switch. */
STATIC VOID PlicLocipriWrite(UINT32 reg, UINT32 val)
{
    switch (reg) {
        case 0:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(0),  val); break;
        case 1:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(1),  val); break;
        case 2:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(2),  val); break;
        case 3:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(3),  val); break;
        case 4:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(4),  val); break;
        case 5:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(5),  val); break;
        case 6:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(6),  val); break;
        case 7:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(7),  val); break;
        case 8:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(8),  val); break;
        case 9:  PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(9),  val); break;
        case 10: PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(10), val); break;
        case 11: PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(11), val); break;
        case 12: PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(12), val); break;
        case 13: PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(13), val); break;
        case 14: PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(14), val); break;
        default: PLIC_CSR_WRITE(PLIC_CSR_LOCIPRI(15), val); break;
    }
}

STATIC UINT32 PlicLocipriRead(UINT32 reg)
{
    switch (reg) {
        case 0:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(0));
        case 1:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(1));
        case 2:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(2));
        case 3:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(3));
        case 4:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(4));
        case 5:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(5));
        case 6:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(6));
        case 7:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(7));
        case 8:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(8));
        case 9:  return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(9));
        case 10: return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(10));
        case 11: return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(11));
        case 12: return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(12));
        case 13: return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(13));
        case 14: return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(14));
        default: return PLIC_CSR_READ(PLIC_CSR_LOCIPRI(15));
    }
}

STATIC UINT32 HalIrqSetPrio(UINT32 hwiNum, UINT16 priority)
{
    if (hwiNum >= PLIC_VECTOR_MAX) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    if (priority >= PLIC_PRIO_LEVELS) {
        return LOS_ERRNO_HWI_PRIO_INVALID;
    }
    /* Vectors below PLIC_PRIO_VECTOR_BASE have no priority field. */
    if (hwiNum < PLIC_PRIO_VECTOR_BASE) {
        return LOS_OK;
    }

    UINT32 idx = hwiNum - PLIC_PRIO_VECTOR_BASE;
    UINT32 reg = idx / PLIC_LOCIPRI_PER_REG;
    UINT32 shift = (idx % PLIC_LOCIPRI_PER_REG) * PLIC_LOCIPRI_FIELD_BITS;
    UINT32 val = PlicLocipriRead(reg);

    val &= ~(PLIC_LOCIPRI_FIELD_MASK << shift);
    val |= PLIC_PRIO_TO_HW(priority) << shift;
    PlicLocipriWrite(reg, val);
    return LOS_OK;
}

STATIC UINT32 HalCurIrqGet(VOID)
{
    UINT32 mcause;

    __asm__ volatile("csrr %0, %1" : "=r"(mcause) : "i"(PLIC_CSR_MCAUSE));
    return mcause & PLIC_MCAUSE_ID_MASK;
}

STATIC UINT32 HalIrqTrigger(HWI_HANDLE_T hwiNum)
{
    /* himideerv200 has no software-pending CSR. */
    (VOID)hwiNum;
    return LOS_NOK;
}

STATIC UINT32 HalIrqSetPriority(HWI_HANDLE_T hwiNum, HWI_PRIOR_T priority)
{
    return HalIrqSetPrio(hwiNum, (UINT16)priority);
}

/* Interrupt entry: pending is cleared before the handler runs (see DwApbTickIrqHandler). */
__attribute__((section(".interrupt.text"))) STATIC VOID HalIrqHandler(VOID)
{
    UINT32 hwiNum = HalCurIrqGet();

    if ((hwiNum >= PLIC_VECTOR_MAX) || (hwiNum >= OS_HWI_MAX_NUM)) {
        return;
    }
    (VOID)HalIrqClear(hwiNum);
    OsIntHandle(hwiNum, &g_hwiHandleForm[hwiNum]);
}

STATIC HwiControllerOps g_hwiControllerOps = {
    .triggerIrq     = HalIrqTrigger,
    .clearIrq       = HalIrqClear,
    .enableIrq      = HalIrqUnmask,
    .disableIrq     = HalIrqMask,
    .setIrqPriority = HalIrqSetPriority,
    .getCurIrqNum   = HalCurIrqGet,
    .getHandleForm  = HalGetHandleForm,
    .handleIrq      = HalIrqHandler,
};

HwiControllerOps *HwiControllerOpsGet(VOID)
{
    return &g_hwiControllerOps;
}
