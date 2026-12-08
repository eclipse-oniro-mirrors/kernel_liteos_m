/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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

#include "los_timer.h"
#include "los_config.h"
#include "los_tick.h"
#include "los_interrupt.h"
#include "los_arch_interrupt.h"
#include "los_hwi_pri.h"
#include "los_debug.h"
#include "los_typedef.h"
#include "asm/register_config.h"
#include "asm/interrupt_config.h"

#ifndef DW_APB_TIMER_BASE
#error "DW_APB_TIMER_BASE must be defined by the board (asm/register_config.h or soc.h)"
#endif

#ifndef DW_APB_TIMER_IRQ
#ifdef NUM_HAL_INTERRUPT_TIMER
#define DW_APB_TIMER_IRQ           NUM_HAL_INTERRUPT_TIMER
#else
#error "DW_APB_TIMER_IRQ or NUM_HAL_INTERRUPT_TIMER must be defined by the board"
#endif
#endif

#ifndef DW_APB_TIMER_CLOCK
#ifdef TIMER_CLOCK
#define DW_APB_TIMER_CLOCK         TIMER_CLOCK
#else
#define DW_APB_TIMER_CLOCK         OS_SYS_CLOCK
#endif
#endif

#ifndef DW_APB_TIMER_IRQ_PRIO
#define DW_APB_TIMER_IRQ_PRIO      2
#endif

#ifndef DW_APB_TIMER_UNLOCK_VAL
#define DW_APB_TIMER_UNLOCK_VAL    0x5A5A5A5Au
#endif

/* DW APB timer register offsets (standard layout). */
#define DW_APB_TIMER_LOAD0         0x00
#define DW_APB_TIMER_LOAD1         0x04
#define DW_APB_TIMER_CURRENT       0x08
#define DW_APB_TIMER_CONTROL       0x10
#define DW_APB_TIMER_EOI           0x14

/* Control register: 0x0 = disabled, 0x3 = enable + user-defined mode
 * (periodic, reloads from LOAD). 0x5 = one-shot, used only by the PM wakeup
 * re-arm. */
#define DW_APB_TIMER_CTRL_DISABLE  0x0u
#define DW_APB_TIMER_CTRL_PERIODIC 0x3u
#define DW_APB_TIMER_CTRL_ONESHOT  0x5u

/* CONTROL bit5: request a latch of the current count; bit6: latch complete */
#define DW_APB_TIMER_CNT_REQ        (1u << 5)
#define DW_APB_TIMER_CNT_LOCK       (1u << 6)

/* 
 * Poll limit for the cnt_req/cnt_lock capture handshake. The handshake is only
 * compiled when the board declares DW_APB_TIMER_CURRENT_BROKEN; this limit is a
 * backstop: should some IP not implement bit6, fall back to a bare read on
 * timeout — getCycle must never become an infinite loop (the CPUP sampling path
 * calls it on every task switch).
 */
#ifndef DW_APB_TIMER_CAPTURE_TIMEOUT
#define DW_APB_TIMER_CAPTURE_TIMEOUT 1000u
#endif

#define DW_APB_TIMER_TICK_RELOAD   (DW_APB_TIMER_CLOCK / LOSCFG_BASE_CORE_TICK_PER_SECOND)

#define DW_REG_READ(off)           (*(volatile UINT32 *)(UINTPTR)(DW_APB_TIMER_BASE + (off)))
#define DW_REG_WRITE(off, val)     (*(volatile UINT32 *)(UINTPTR)(DW_APB_TIMER_BASE + (off)) = (val))

/* Board interrupt gate (handles local mie bits vs external controller). */
extern VOID HalIrqEnable(UINT32 vector);
extern VOID HalIrqDisable(UINT32 vector);

STATIC HWI_PROC_FUNC g_sysTickHandler = (HWI_PROC_FUNC)NULL;
STATIC volatile BOOL g_dwApbReloadPending = FALSE;

STATIC VOID DwApbTickIrqHandler(VOID)
{
    /* EOI re-arms the raw-interrupt (edge source) first; the pending bit is
     * already cleared by HalHwiInterruptDone. Do NOT clear it again here:
     * an expiry landing between the two would stick raw_intr high and the
     * tick line would never edge again (field forensics). */
    DW_REG_WRITE(DW_APB_TIMER_EOI, 1);
#ifdef DW_APB_TIMER_EOI_FENCE
    __asm__ __volatile__("fence" ::: "memory");
#endif

    /* 
     * PM wakeup handshake: the one-shot above expires on this tick; put the periodic
     * period back before the handler runs, otherwise ticking would stop after this one.
     */
    if (g_dwApbReloadPending) {
        g_dwApbReloadPending = FALSE;
        DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_DISABLE);
        DW_REG_WRITE(DW_APB_TIMER_LOAD0, DW_APB_TIMER_TICK_RELOAD);
        DW_REG_WRITE(DW_APB_TIMER_LOAD1, 0);
        DW_REG_WRITE(DW_APB_TIMER_EOI, 1);
        DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_PERIODIC);
    }

    if (g_sysTickHandler != NULL) {
        g_sysTickHandler(NULL);
    }
}

STATIC UINT32 DwApbTickStart(HWI_PROC_FUNC handler)
{
    g_sysTickHandler = handler;

    UINT32 ret = LOS_HwiCreate(DW_APB_TIMER_IRQ, DW_APB_TIMER_IRQ_PRIO, 0, (HWI_PROC_FUNC)DwApbTickIrqHandler, NULL);
    if (ret != LOS_OK) {
        PRINT_ERR("DW APB timer HwiCreate failed: 0x%x\n", ret);
        return ret;
    }

#ifdef DW_APB_TIMER_NEED_UNLOCK
    *(volatile UINT32 *)(UINTPTR)DW_APB_TIMER_LOCK_BASE = DW_APB_TIMER_UNLOCK_VAL;
#endif
    DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_DISABLE);
    DW_REG_WRITE(DW_APB_TIMER_LOAD0, DW_APB_TIMER_TICK_RELOAD);
    /* LOAD_COUNT1 is the high word of the 64-bit cascade (LOAD1:LOAD0);
     * the reload fits 32 bits on every current board, so high word = 0. */
    DW_REG_WRITE(DW_APB_TIMER_LOAD1, 0);
    DW_REG_WRITE(DW_APB_TIMER_EOI, 1);
#ifdef DW_APB_TIMER_EOI_FENCE
    __asm__ __volatile__("fence" ::: "memory");
#endif

    HalIrqEnable(DW_APB_TIMER_IRQ);
    DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_PERIODIC);

    /*
     * MUST stay PERIODIC, never one-shot: the first window fires during
     * OsSchedStart, before mret/MIE — a one-shot would expire and stop,
     * silently losing the interrupt. (Carried over from the vendor timers.)
     */
    return LOS_OK;
}

/* 
 * Whether the counter has been started (counter only, no interrupt; the interrupt
 * belongs to DwApbTickStart). LOS_UDelay/LOS_SysCycleGet
 * rely on getCycle really advancing, while chip_init before the crystal settles
 * (e.g. uapi_clocks_config_mode's voltage/PSRAM calibration) runs before
 * osKernelStart, when the tick interrupt is not up yet. Start counting as early as
 * possible here.
 */
#ifdef DW_APB_TIMER_EARLY_START
STATIC volatile BOOL g_dwApbCounting = FALSE;

STATIC VOID DwApbStartCounting(VOID)
{
    if (g_dwApbCounting) {
        return;
    }
#ifdef DW_APB_TIMER_NEED_UNLOCK
    *(volatile UINT32 *)(UINTPTR)DW_APB_TIMER_LOCK_BASE = DW_APB_TIMER_UNLOCK_VAL;
#endif
    DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_DISABLE);
    DW_REG_WRITE(DW_APB_TIMER_LOAD0, DW_APB_TIMER_TICK_RELOAD);
    DW_REG_WRITE(DW_APB_TIMER_LOAD1, 0);
    DW_REG_WRITE(DW_APB_TIMER_EOI, 1);
    DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_PERIODIC);
    g_dwApbCounting = TRUE;
}
#endif /* DW_APB_TIMER_EARLY_START */

STATIC UINT64 DwApbGetCycle(UINT32 *period)
{
    UINT32 cur;

    if (period != NULL) {
        *period = DW_APB_TIMER_TICK_RELOAD;
    }

#ifdef DW_APB_TIMER_EARLY_START
    DwApbStartCounting();
#endif

#ifdef DW_APB_TIMER_CURRENT_BROKEN
    /*
     * A bare CURRENT_VALUE read returns 0 on this IP, so the cnt_req/cnt_lock
     * capture handshake must run first (CONTROL bit5 requests, bit6 latches) —
     * the same sequence as vendor tick_timer.c's machine_timer_get_cur_count().
     */
    UINT32 ctrl = DW_REG_READ(DW_APB_TIMER_CONTROL);
    UINT32 guard = DW_APB_TIMER_CAPTURE_TIMEOUT;

    DW_REG_WRITE(DW_APB_TIMER_CONTROL, ctrl | DW_APB_TIMER_CNT_REQ);
    while (((DW_REG_READ(DW_APB_TIMER_CONTROL) & DW_APB_TIMER_CNT_LOCK) != DW_APB_TIMER_CNT_LOCK) &&
           (--guard != 0u)) {
    }
    cur = DW_REG_READ(DW_APB_TIMER_CURRENT);
    DW_REG_WRITE(DW_APB_TIMER_CONTROL, ctrl); /* clear cnt_req, resume counting */
#else
    /* Upstream path: CURRENT_VALUE is directly readable, no handshake. */
    cur = DW_REG_READ(DW_APB_TIMER_CURRENT);
#endif

    if (cur > DW_APB_TIMER_TICK_RELOAD) {
        cur = 0; /* bad-read guard: avoid a huge period jump from unsigned underflow */
    }
    return (UINT64)(DW_APB_TIMER_TICK_RELOAD - cur);
}

#ifdef DW_APB_TIMER_REARM_ON_FIRST_RELOAD
/* Set when the tick has been (re)armed with MIE about to go live. */
STATIC volatile BOOL g_dwApbTickArmed = FALSE;
#endif

STATIC UINT64 DwApbReload(UINT64 nextResponseTime)
{
    /* No-op reload: periodic mode only. KNOWN LIMITATION: with tickless
     * enabled the kernel's reprogramming is ignored — tickless degrades
     * to plain periodic ticking. NOT verified under an actual tickless
     * build; proper support needs one-shot reload AND a working getCycle
     * (see CURRENT_BROKEN) together. */
    (VOID)nextResponseTime;
#ifdef DW_APB_TIMER_REARM_ON_FIRST_RELOAD
    /* First-reload CLIC fix (the only reload the periodic kernel issues —
     * OsSchedSetNextExpire is a stub under LOSCFG_KERNEL_TICK_PERIODIC):
     * (a) dead-latched ip — flush via clearIrq so the next edge is clean;
     * (b) HalIrqInit's blanket disable-all ran AFTER DwApbTickStart and zeroed
     *     ie[43]+ctl[43] — re-arm priority+enable here (safe: post-mret, MIE=1). */
    if (!g_dwApbTickArmed) {
        HwiControllerOps *ops = HwiControllerOpsGet();
        g_dwApbTickArmed = TRUE;
        DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_DISABLE);
        DW_REG_WRITE(DW_APB_TIMER_EOI, 1);   /* drop the asserted raw level */
#ifdef DW_APB_TIMER_EOI_FENCE
        __asm__ __volatile__("fence" ::: "memory");
#endif
        if (ops != NULL) {
            if (ops->clearIrq != NULL) {
                (VOID)ops->clearIrq(DW_APB_TIMER_IRQ);  /* (a) drop the dead-latched ip */
            }
            /* (b) restore ie[43]+ctl[43] zeroed by HalIrqInit; set priority
             * before enable (matches DwApbTickStart's HwiCreate+Enable order). */
            if (ops->setIrqPriority != NULL) {
                (VOID)ops->setIrqPriority(DW_APB_TIMER_IRQ, DW_APB_TIMER_IRQ_PRIO);
            }
            if (ops->enableIrq != NULL) {
                (VOID)ops->enableIrq(DW_APB_TIMER_IRQ);  /* (b) re-arm ie cleared by HalIrqInit */
            }
        }
        DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_PERIODIC);
    }
#endif
    return nextResponseTime;
}

STATIC VOID DwApbLock(VOID)
{
    HalIrqDisable(DW_APB_TIMER_IRQ);
}

STATIC VOID DwApbUnlock(VOID)
{
    HalIrqEnable(DW_APB_TIMER_IRQ);
}

STATIC ArchTickTimer g_dwApbTickTimer = {
    .freq = DW_APB_TIMER_CLOCK,
    .irqNum = DW_APB_TIMER_IRQ,
    .periodMax = LOSCFG_BASE_CORE_TICK_RESPONSE_MAX,
    .init = DwApbTickStart,
    .getCycle = DwApbGetCycle,
    .reload = DwApbReload,
    .lock = DwApbLock,
    .unlock = DwApbUnlock,
    .tickHandler = NULL,
};

/* Sole provider on DW-APB boards; weak for a future board override. */
__attribute__((weak)) ArchTickTimer *ArchSysTickTimerGet(VOID)
{
    return &g_dwApbTickTimer;
}

#ifdef LOSCFG_ARCH_RISCV32
/* Idle low-power entry (WFI), kept beside the tick per kernel convention
 * (every arch los_timer.c defines it alongside). Weak: a board wanting a
 * deeper idle overrides it. */
__attribute__((weak)) UINT32 ArchEnterSleep(VOID)
{
    wfi();
    return LOS_OK;
}
#endif

/*
 * Stop the tick timer: disable CONTROL and clear any pending tick interrupt
 * (called before entering PM sleep).
 */
VOID HalClockDisable(VOID)
{
    HwiControllerOps *ops = HwiControllerOpsGet();
 
    DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_DISABLE);
    DW_REG_WRITE(DW_APB_TIMER_EOI, 1);
    if ((ops != NULL) && (ops->clearIrq != NULL)) {
        (VOID)ops->clearIrq(DW_APB_TIMER_IRQ);
    }
}
 
/*
 * Re-arm the tick with the PM compensation value after wakeup: one-shot mode plus
 * the reload value in LOAD. The next tick is restored to periodic mode with
 * OS_CYCLE_PER_TICK by DwApbTickIrqHandler.
 */
VOID HalClockEnableAndReload(UINT32 value)
{
    DW_REG_WRITE(DW_APB_TIMER_LOAD0, value);
    DW_REG_WRITE(DW_APB_TIMER_LOAD1, 0);
    DW_REG_WRITE(DW_APB_TIMER_CONTROL, DW_APB_TIMER_CTRL_ONESHOT);
    g_dwApbReloadPending = TRUE;
}
