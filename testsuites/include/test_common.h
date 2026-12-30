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
 * This file provides common test utilities shared across all test suites:
 *   - TEST_DELAY          : tick-based wait (LOS_TaskDelay loop)
 *   - TEST_BUSY_DELAY     : cycle-based busy-wait with runtime calibration
 *   - TEST_CASE_ISOLATE   : cases that must be enabled manually and may fail
 *   - OsTestCalibrateBusyDelay : calibrates TEST_BUSY_DELAY at startup
 */

#ifndef _TEST_COMMON_H
#define _TEST_COMMON_H

#include "los_config.h"
#include "los_task.h"
#include "los_tick.h"

/* Case isolation: wraps a registration or scheduling statement so that the case is not
 * registered or executed by default; it must be enabled manually to run, and it may fail.
 * The wrapped statement is discarded and no code is emitted. Remove the macro to restore
 * the plain registration call. Every registration style takes the same form:
 *     TEST_CASE_ISOLATE(ItXxx());
 *     TEST_CASE_ISOLATE(TEST_ADD_CASE("ItXxx", TestXxx, layer, module, level, type));
 *     TEST_CASE_ISOLATE(RUN_ONE_TESTCASE_M(TestXxx, TEST_FN_XXX));
 */
#define TEST_CASE_ISOLATE(...) ((void)0)

/* Runtime-calibrated busy-wait iterations per tick.
 * 0 = not yet calibrated; TEST_BUSY_DELAY falls back to g_sysClock estimate.
 * Set by OsTestCalibrateBusyDelay() before any test case runs.
 */
extern volatile UINT32 g_itersPerTick;
VOID OsTestCalibrateBusyDelay(VOID);

/* Tick-based delay: yields CPU via LOS_TaskDelay(1) in a loop.
 * Exits early when (count) >= (target) or timeout ticks elapse.
 * CPU-speed independent — works on both real hardware and the emulated arm.
 */
#define TEST_DELAY(count, target, timeout) \
    do { \
        UINT32 _wait = (timeout); \
        while ((count) < (target) && _wait > 0) { \
            LOS_TaskDelay(1); \
            _wait--; \
        } \
    } while (0)

/* Cycle-based busy-wait: spins without yielding.
 * Uses g_itersPerTick (calibrated at startup) to compute the iteration
 * limit so that the wait lasts approximately (timeout) ticks.
 * Falls back to g_sysClock-based estimate if calibration was not run.
 */
#define TEST_BUSY_DELAY_CYCLES_PER_ITER 10
#define TEST_BUSY_DELAY(count, target, timeout) \
    do { \
        UINT32 _busLimit = (g_itersPerTick != 0) ? (g_itersPerTick * (UINT32)(timeout)) : \
            (UINT32)(((UINT64)g_sysClock * (UINT64)(timeout)) / \
                     ((UINT64)LOSCFG_BASE_CORE_TICK_PER_SECOND * TEST_BUSY_DELAY_CYCLES_PER_ITER)); \
        volatile UINT32 _busI = 0; \
        while ((count) < (target) && _busI < _busLimit) { \
            _busI++; \
        } \
    } while (0)

#endif /* _TEST_COMMON_H */
