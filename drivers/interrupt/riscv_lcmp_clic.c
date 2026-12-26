/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 * Copyright (c) 2026-2026 HiSilicon (Shanghai) Technologies Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of the following disclaimer in the documentation and/or other materials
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
 * Description: CLIC interrupt controller driver for HI3322 (LinxCore).
 *              CLIC uses memory-mapped registers (base CLIC_BASE_ADDR from
 *              the board's soc.h, struct layout in clic.h), non-vector mode,
 *              all traps dispatch via mtvec.
 */

#include "los_interrupt.h"
#include "los_hwi_pri.h"
#include "los_arch_interrupt.h"
#include "soc.h"
#include "clic.h"

/* clicintattr: non-vectored (bit0=0), M-mode ([7:6]=3). Trigger mode is a board
 * property, so it stays overridable:
 *   - default: edge (bit1=1) — required so a software write to clicintip latches
 *     (LOS_HwiTrigger / the hwi testsuites depend on it, see clic.h), and it is
 *     the upstream behaviour;
 *   - a board needing level-triggered delivery defines
 *     CLIC_DEFAULT_TRIG_MODE = 0 in its target_config.h instead of patching this
 *     driver, and re-selects edge per-vector where a software trigger is needed. */
#ifndef CLIC_DEFAULT_TRIG_MODE
#define CLIC_DEFAULT_TRIG_MODE  CLIC_ATTR_EDGE_TRIG
#endif
#define CLIC_ATTR_MMODE      (CLIC_ATTR_MODE_M | CLIC_DEFAULT_TRIG_MODE)

/* cliccfg: nlbits=4, bit0=0 (non-vector global) */
#define CLIC_CFG_VALUE       (4u << 1)

#define CLIC_INTCTL_DEF      0xFFu

/*
 * mcause CSR layout on CLIC parts: bit31 = interrupt (1) vs exception (0);
 * bits 11:0 = interrupt/exception code (standard domain); the upper half is
 * NOT free — CLIC folds previous-state bits there (mpp at 30:28, fpp at
 * 13:12). Board log 2026-09-24 (source repo, D-route hard-float build):
 * machine-timer IRQ arrived with mcause 0xB800302B (fpp=11), so the old
 * 31-bit mask turned ID 43 into 12331 — tick misrouted and the whole system
 * ran ~100x slow in wall time (fpu R9: LOS_TickCountGet frozen at 1,
 * Pressure003 at ~250ms per 256B RAM write). Mask with the standard code
 * field only.
 */
#define MCAUSE_INT_BIT       0x80000000u
#define MCAUSE_INT_ID_MASK   0xFFFu

#define CLIC_CFG_REGISTER_BITS_NUM 8U
#define CLIC_CFG_INTERRUPT_OFFSET  1U
#define SET_SYS_PRIOR(usrPrior) \
    ((UINT8)((UINT8)(LOSCFG_HWI_PRIO_LIMIT - 1) + CLIC_CFG_INTERRUPT_OFFSET - (usrPrior)))

#if LOSCFG_HWI_PRIO_LIMIT > (1U << REG_CLIC_INFO_CLICINTCTLBITS)
#error "LOSCFG_HWI_PRIO_LIMIT exceeds CLIC hardware level bits (REG_CLIC_INFO_CLICINTCTLBITS)."
#endif

__attribute__((aligned(64))) HWI_PROC_FUNC g_vectorIntTable[OS_HWI_MAX_NUM] = {0};

STATIC UINT32 g_clicCfgLevelBitsNum = 1;

/* Byte access with fence — CLIC requires a fence around each MMIO access. */
static inline void clic_w8(volatile UINT8 *reg, uint8_t v)
{
    *reg = v;
    __asm__ __volatile__("fence" ::: "memory");
}

static inline uint8_t clic_r8(volatile UINT8 *reg)
{
    __asm__ __volatile__("fence" ::: "memory");
    return *reg;
}

STATIC UINT32 HalIrqClear(UINT32 hwiNum)
{
    if (hwiNum >= OS_HWI_MAX_NUM) {
        return LOS_ERRNO_HWI_NUM_INVALID; /* 对齐 HalIrqSetPrio 的 errno 语义 */
    }
    clic_w8(&CLIC_REG->intCtrl[hwiNum].ip, 0);
    return LOS_OK;
}

STATIC UINT32 HalIrqTrigger(UINT32 hwiNum)
{
    if (hwiNum >= OS_HWI_MAX_NUM) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    clic_w8(&CLIC_REG->intCtrl[hwiNum].ip, 1);
    return LOS_OK;
}

STATIC UINT32 HalIrqUnmask(UINT32 hwiNum)
{
    if (hwiNum >= OS_HWI_MAX_NUM) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    clic_w8(&CLIC_REG->intCtrl[hwiNum].ie, 1);
    return LOS_OK;
}

STATIC UINT32 HalIrqMask(UINT32 hwiNum)
{
    if (hwiNum >= OS_HWI_MAX_NUM) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    clic_w8(&CLIC_REG->intCtrl[hwiNum].ie, 0);
    return LOS_OK;
}

/* Read back the per-interrupt enable / pending bits (same API as the hs-fbb LCMP CLIC driver). */
UINT32 HalIrqMaskGet(UINT32 hwiNum, UINT8 *isMask)
{
    if ((hwiNum >= OS_HWI_MAX_NUM) || (isMask == NULL)) {
        return LOS_NOK;
    }
    *isMask = clic_r8(&CLIC_REG->intCtrl[hwiNum].ie);
    return LOS_OK;
}

UINT32 HalIrqPendingGet(UINT32 hwiNum, UINT8 *isPending)
{
    if ((hwiNum >= OS_HWI_MAX_NUM) || (isPending == NULL)) {
        return LOS_NOK;
    }
    *isPending = clic_r8(&CLIC_REG->intCtrl[hwiNum].ip);
    return LOS_OK;
}

STATIC UINT32 HalIrqSetPrio(UINT32 hwiNum, HWI_PRIOR_T priority)
{
    if (hwiNum >= OS_HWI_MAX_NUM) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    if (priority >= LOSCFG_HWI_PRIO_LIMIT) {
        return LOS_ERRNO_HWI_PRIO_INVALID;
    }
    UINT8 localLevel = SET_SYS_PRIOR(priority);
    localLevel = (UINT8)((UINT32)localLevel << (8U - g_clicCfgLevelBitsNum));
    UINT8 mask = ((UINT8)(-1)) >> g_clicCfgLevelBitsNum;
    UINT8 clicIntCtl = clic_r8(&CLIC_REG->intCtrl[hwiNum].ctl);
    clicIntCtl = (UINT8)((clicIntCtl & mask) | localLevel);
    clic_w8(&CLIC_REG->intCtrl[hwiNum].ctl, clicIntCtl);
    return LOS_OK;
}

STATIC UINT32 HalCurIrqGet(VOID)
{
    UINT32 mcause;
    __asm__ volatile("csrr %0, mcause" : "=r"(mcause));
    if ((mcause & MCAUSE_INT_BIT) == 0) {
        return 0;
    }
    return mcause & MCAUSE_INT_ID_MASK;
}

/* 
 * Raw write of clicintattr[i]: vectored[0], trig[1], polarity[2], mode[7:6].
 * Compose from the CLIC_ATTR_* macros; board-facing API, declared in clic.h.
 */
UINT32 HalIrqSetClicIntAttr(UINT32 hwiNum, UINT8 clicintattr)
{
    if (hwiNum >= OS_HWI_MAX_NUM) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    clic_w8(&CLIC_REG->intCtrl[hwiNum].attr, clicintattr);
    return LOS_OK;
}

/* Point vector-table slot hwiNum at handler (same API as the hs-fbb LCMP CLIC driver). */
UINT32 HalIrqSetHandler(UINT32 hwiNum, HWI_PROC_FUNC handler)
{
    UINT32 intSave;
    if (hwiNum >= OS_HWI_MAX_NUM) {
        return LOS_ERRNO_HWI_NUM_INVALID;
    }
    intSave = LOS_IntLock();
    g_vectorIntTable[hwiNum] = handler;
    LOS_IntRestore(intSave);
    return LOS_OK;
}

/* Driver-owned ops table (arm_nvic.c pattern): the selected driver owns
 * g_hwiControllerOps + HwiControllerOpsGet; the arch layer only consumes them via
 * HwiControllerOpsGet() (e.g. HalHwiInterruptDone). Statically initialized —
 * complete from the first instruction, no init-order window. */
STATIC HwiControllerOps g_hwiControllerOps = {
    .triggerIrq     = HalIrqTrigger,
    .clearIrq       = HalIrqClear,
    .enableIrq      = HalIrqUnmask,
    .disableIrq     = HalIrqMask,
    .setIrqPriority = HalIrqSetPrio,
    .getCurIrqNum   = HalCurIrqGet,
    .getHandleForm  = HalGetHandleForm,
    .setIrqHandler  = HalIrqSetHandler,
};

HwiControllerOps *HwiControllerOpsGet(VOID)
{
    return &g_hwiControllerOps;
}

LITE_OS_SEC_TEXT_INIT VOID HalIrqInit(VOID)
{
    clic_w8(&CLIC_REG->cfg, CLIC_CFG_VALUE);

    for (UINT32 i = 0; i < CLIC_CFG_REGISTER_BITS_NUM; i++) {
        if (((UINT8)(LOSCFG_HWI_PRIO_LIMIT - 1) & ((0x80U) >> i)) != 0) {
            g_clicCfgLevelBitsNum = 8U - i;
            break;
        }
    }

    for (UINT32 i = 0; i < OS_HWI_MAX_NUM; i++) {
        clic_w8(&CLIC_REG->intCtrl[i].ie, 0);       /* disable first — prevents re-pend */
        clic_w8(&CLIC_REG->intCtrl[i].ip, 0);       /* clear pending */
        clic_w8(&CLIC_REG->intCtrl[i].attr, CLIC_ATTR_MMODE);
        clic_w8(&CLIC_REG->intCtrl[i].ctl, CLIC_INTCTL_DEF);
    }
    /* mtvec is CPU-level trap configuration — set by the arch HalHwiInit
     * (see arch/risc-v/src/los_interrupt.c), not by this driver. */
}
