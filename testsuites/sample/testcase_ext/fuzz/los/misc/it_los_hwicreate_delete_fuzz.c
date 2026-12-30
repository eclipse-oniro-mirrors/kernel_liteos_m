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

/* ItFuzzLosHwi: LOS_HwiCreate/Delete */
/* DTFuzz: mutate target API params, pre-create resource, cleanup */

#include "it_los_misc_fuzz.h"

static VOID __attribute__((unused)) FzHwiHandler(VOID *parm) { (VOID)parm; }
static VOID __attribute__((unused)) FzTaskEntry(UINT32 arg)
{
    for (;;) { LOS_TaskDelay(10 + (arg & 0xF)); }
}

/* Summary: HwiCreate/HwiDelete(irqNum); expects the calls to behave as documented. */
static UINT32 TestCase(VOID)
{
    INIT_FuzzEnvironment();

    UINT32 ret;
    for (int i = 0; i < CYCLE_TOTAL_TIMES; i++) {
        FuzzWatchdogFeed(); FuzzHeartbeat(i);
        /* mutation safety: irq numbers 0..63 are ALL live system peripherals on
         * the board (TIMER/RTC/I2C/GPIO/SOFT/UART...) -- biased small values would
         * delete/replace system handlers (e.g. tick) -> watchdog reset. Map the
         * mutation into the 200..249 high range (no system peripheral lives
         * there) plus keep the out-of-range error path. */
        UINT32 irqNum = 200 + ((*(UINT32 *)DT_SetGetU32(&g_element[0], 0)) % 50);
        UINT32 irqRaw = *(UINT32 *)DT_SetGetU32(&g_element[0], 0) % 256;
        if (irqRaw >= 250) {
            irqNum = irqRaw + 1000;   /* out-of-range: exercise the invalid-arg branch */
        }
        ret = LOS_HwiCreate(irqNum, 5, 0, (HWI_PROC_FUNC)FzHwiHandler, NULL);
        if (ret == LOS_OK) { (VOID)LOS_HwiDelete(irqNum, NULL); }
    }
    /* directed: trigger/clear on a self-created high-range hwi */
    {
        if (LOS_HwiCreate(210, 5, 0, (HWI_PROC_FUNC)FzHwiHandler, NULL) == LOS_OK) {
            TestHwiTrigger(210);
            TestHwiClear(210);
            (VOID)LOS_HwiDelete(210, NULL);
        }
    }
    DT_Clear(g_element);
    CLEAR_FuzzEnvironment();
    return 0;
}

VOID ItFuzzLosHwi(VOID)
{
    TEST_ADD_CASE("ItFuzzLosHwi", TestCase, TEST_LOS, TEST_FN_KERNEL_IRQ, TEST_LEVEL0, TEST_FUNCTION);
}
