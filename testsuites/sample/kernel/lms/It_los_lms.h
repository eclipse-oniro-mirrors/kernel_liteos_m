/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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
 */

#ifndef IT_LOS_LMS_H
#define IT_LOS_LMS_H

#include "osTest.h"
#include "los_memory.h"
#include "los_config.h"
#include "iCunit.h"
#include "los_lms_pri.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

#define INDEX_MAX                        20
#define PAGE_SIZE                        (0x1000U)

extern char g_testLmsPool[2 * PAGE_SIZE];

VOID ItLosLms001(void);
VOID ItLosLms002(void);
VOID ItLosLms003(void);
VOID ItLosLms004(void);
VOID ItLosLms005(void);
VOID ItLosLms006(void);
VOID ItLosLms007(void);
VOID ItLosLms008(void);
VOID ItLosLms009(void);
VOID ItLosLms010(void);
VOID ItLosLms011(void);
VOID ItLosLms012(void);
VOID ItLosLms013(void);
VOID ItLosLms014(void);
VOID ItLosLms015(void);
VOID ItLosLms016(void);
VOID ItLosLms017(void);
VOID ItLosLms018(void);
VOID ItLosLms019(void);
VOID ItLosLms020(void);
VOID ItLosLms021(void);
VOID ItLosLms022(void);
VOID ItLosLms023(void);
VOID ItLosLms024(void);
/* LMS compatibility & new feature coverage tests */
VOID ItLosLms025(void);
VOID ItLosLms026(void);
VOID ItLosLms027(void);
VOID ItLosLms028(void);
VOID ItLosLms029(void);
VOID ItLosLms030(void);
VOID ItLosLms031(void);
/* LMS pool-table/shadow/report edge coverage tests */
VOID ItLosLms032(void);
VOID ItLosLms033(void);
VOID ItLosLms034(void);
VOID ItLosLms035(void);
VOID ItLosLms036(void);
VOID ItLosLms037(void);
VOID ItLosLms038(void);
VOID ItLosLms039(void);
VOID ItLosLms040(void);

#if defined(LOSCFG_PLATFORM_WS63_M) && defined(LOSCFG_KERNEL_LMS)
/* An LMS error report prints a backtrace and a memory dump with interrupts disabled (about 4 s per
 * report under gcov instrumentation). Ticks are lost meanwhile, so the app_task feeder cannot wake
 * up on its 100-tick period and consecutive reports exhaust the 60 s watchdog window. Feed the
 * board watchdog directly between cases instead of relying on the scheduler. Only the physical board
 * with LMS enabled provides this hook; elsewhere it compiles to nothing. */
extern void ws63_watchdog_feed(void);
#define LMS_FEED_WDT() ws63_watchdog_feed()
#else
#define LMS_FEED_WDT()
#endif

/* ==================== LMS Test Sandbox ==================== */

#define LMS_TEST_SANDBOX_SIZE  (2 * PAGE_SIZE)
extern CHAR g_lmsSandboxBuf[LMS_TEST_SANDBOX_SIZE];
extern BOOL g_lmsSandboxFirstCall;

typedef UINT32 (*LmsTestImplFn)(VOID *pool);

static inline UINT32 LmsTestRunInSandbox(LmsTestImplFn impl, UINT32 poolSize)
{
    UINT32 ret;

    if (poolSize > LMS_TEST_SANDBOX_SIZE) {
        poolSize = LMS_TEST_SANDBOX_SIZE;
    }
    if (!g_lmsSandboxFirstCall) {
        /* DeInit must run BEFORE the wipe: LOS_MemDeInit unregisters the pool
         * from the LMS check list first, so the memset below is no longer
         * LMS-checked. Wiping first would store into the still-registered
         * pool's PAINT-marked header ([pool, firstNode)) and emit a spurious
         * "UnKnown Error / Illegal WRITE" report at every sandbox re-init
         * (11 reports on the board, 14 on the emulated arm; each dumps backtrace+memory with
         * interrupts locked for ~4s under gcov, risking watchdog reset). */
        (VOID)LOS_MemDeInit(g_lmsSandboxBuf);
        (VOID)memset_s(g_lmsSandboxBuf, LMS_TEST_SANDBOX_SIZE, 0, LMS_TEST_SANDBOX_SIZE);
    }
    g_lmsSandboxFirstCall = FALSE;
#ifdef LOSCFG_KERNEL_MEM_SLAB_EXTENTION
    if (LOS_MemPoolInit(g_lmsSandboxBuf, poolSize, 0) != LOS_OK) {
        return LOS_NOK;
    }
#else
    if (LOS_MemInit(g_lmsSandboxBuf, poolSize) != LOS_OK) {
        return LOS_NOK;
    }
#endif
    ret = impl(g_lmsSandboxBuf);
    OsLmsErrorHookSet(NULL);
    return ret;
}

#define LMS_TEST_RUN_IN_SANDBOX(impl_fn, pool_size) \
    LmsTestRunInSandbox((impl_fn), (pool_size))

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* IT_LOS_LMS_H */
