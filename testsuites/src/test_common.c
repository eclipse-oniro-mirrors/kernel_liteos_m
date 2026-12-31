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

#include "test_common.h"
#include "los_debug.h"
#include "los_swtmr.h"

volatile UINT32 g_itersPerTick = 0;

/* ===========================================================================
 * Busy-wait calibration
 *
 * Two implementations selected at compile time:
 *   - LOSCFG_BASE_CORE_SWTMR == 1  -> software-timer approach (preferred)
 *   - else                          -> LOS_SysCycleGet fallback
 *
 * The swtmr approach measures actual CPU instruction throughput by counting
 * loop iterations between two swtmr triggers (exactly 10 ticks apart).
 * This works on the emulated arm where CPU speed != SysTick virtual clock frequency.
 *
 * The fallback uses LOS_SysCycleGet() across LOS_TaskDelay(10) and assumes
 * CPU frequency == g_sysClock (true on real hardware, not on the emulated arm).
 * ======================================================================== */
#ifdef LOSCFG_BASE_CORE_SWTMR

/* --- swtmr-based calibration --- */
/*
 * State machine: swtmr (period=10 ticks) drives the calibration.
 *   IDLE     -> 1st trigger -> COUNTING  (task starts counting loop iterations)
 *   COUNTING -> 2nd trigger -> DONE      (task stops, computes iters_per_tick)
 *   DONE     -> subsequent triggers ignored
 */
#define CALIB_IDLE      0
#define CALIB_COUNTING   1
#define CALIB_DONE       2

static volatile UINT32 g_calibState = CALIB_IDLE;
static volatile UINT32 g_calibCount = 0;

static VOID OsTestCalibSwtmrHandler(UINTPTR arg)
{
    (void)arg;
    if (g_calibState == CALIB_IDLE) {
        g_calibState = CALIB_COUNTING;          /* 1st trigger: start */
    } else if (g_calibState == CALIB_COUNTING) {
        g_calibState = CALIB_DONE;              /* 2nd trigger: stop */
    }
    /* DONE: further triggers are no-ops */
}

VOID OsTestCalibrateBusyDelay(VOID)
{
    UINT32 swTmrID;
    UINT32 ret;

    g_calibState = CALIB_IDLE;
    g_calibCount = 0;
    g_itersPerTick = 0;

    ret = LOS_SWTMR_CREATE(10, LOS_SWTMR_MODE_PERIOD | LOS_SWTMR_ALIGN_FLAG,
                          (SWTMR_PROC_FUNC)OsTestCalibSwtmrHandler,
                          &swTmrID, 0);
    if (ret != LOS_OK) {
        PRINTK("[calibrate] swtmr create failed, fallback to g_sysClock\n");
        return;
    }

    ret = LOS_SwtmrStart(swTmrID);
    if (ret != LOS_OK) {
        LOS_SwtmrDelete(swTmrID);
        PRINTK("[calibrate] swtmr start failed, fallback to g_sysClock\n");
        return;
    }

    /* Phase 1: spin-wait for 1st trigger (IDLE -> COUNTING) */
    while (g_calibState == CALIB_IDLE) {
    }

    /* Phase 2: count iterations until 2nd trigger (COUNTING -> DONE) */
    while (g_calibState == CALIB_COUNTING) {
        g_calibCount++;
    }

    /* Exactly 10 ticks elapsed between 1st and 2nd trigger */
    g_itersPerTick = g_calibCount / 10;

    LOS_SwtmrStop(swTmrID);
    LOS_SwtmrDelete(swTmrID);

    PRINTK("[calibrate] count=%u iters_per_tick=%u\n",
            g_calibCount, g_itersPerTick);
}

#else /* !LOSCFG_BASE_CORE_SWTMR */

/* --- fallback: LOS_SysCycleGet across LOS_TaskDelay(10) --- */
VOID OsTestCalibrateBusyDelay(VOID)
{
    UINT64 before, after;
    UINT32 cyclesPerTick;

    before = LOS_SysCycleGet();
    LOS_TaskDelay(10); /* 10, delay 10 ticks for measurement */
    after = LOS_SysCycleGet();

    cyclesPerTick = (UINT32)((after - before) / 10); /* 10, ticks delayed */
    g_itersPerTick = cyclesPerTick / TEST_BUSY_DELAY_CYCLES_PER_ITER;

    PRINTK("[calibrate] cycles_per_tick=%u iters_per_tick=%u\n",
            cyclesPerTick, g_itersPerTick);
}

#endif /* LOSCFG_BASE_CORE_SWTMR */
