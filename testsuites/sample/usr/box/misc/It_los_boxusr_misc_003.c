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

/* boxA_smoke.c - the boxA usr smoke family, single shared copy.
 *
 * Moved verbatim from targets/<board>/liteos_m/box/usr_demo/tboxA/
 * boxA_main.c (user directive: cases belong in testsuites, not in the
 * per-target demo). Each target's box_usr_demo module compiles this
 * file - the name carries "boxA" so boxes.ld routes the object into
 * the boxA slots - and only in control builds (LOSCFG_KERNEL_TEST off):
 * test builds enter through boxTestEntry and run the iCunit suite
 * instead, so the family is unreachable there.
 *
 * BoxUsrSmokeRun(): the demo loop - one pass of the family plus the
 * summary line, then parks; called by boxAEntry. */

/* ItLosBoxUsrMisc003 - soft-double reachability (migrated from the boxA
 * demo smoke family): the box modules use a single-precision FPU, so every
 * double op calls libgcc helpers that live in COMMON_TEXT. A wrong routing
 * would branch into kernel flash and raise IACCVIOL in user mode. */

#include "osTest.h"
#include "syscalls.h"
#include <math.h>            /* frexp - routed into COMMON_TEXT, see liteos.ld */

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

static UINT32 TestCase(VOID)
{
    volatile double da = 1.5;
    volatile double db = 2.25;
    volatile double dc;
    double frac;
    int exp = 0;
    UINT32 fails = 0;

    dc = (da * db) + 0.5;              /* 3.875 : dmul + dadd */
    da = dc * 2.0;                     /* 7.75  : dmul */
    if ((INT32)da != 7) {              /*       : d2iz */
        fails++;
        dprintf("soft double FAIL\n");
    } else {
        frac = frexp(7.75, &exp);      /* 0.96875 * 2^3 */
        if ((exp != 3) || (frac < 0.968) || (frac > 0.969)) {
            fails++;
            dprintf("soft frexp FAIL\n");
        }
    }
    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxUsrMisc003(VOID)
{
#ifndef LOSCFG_ARCH_FPU_DISABLE
    /* Double reachability needs the FPU: with LOSCFG_ARCH_FPU_DISABLE
     * mstatus.FS stays off and the first fld in TestCase traps as an illegal
     * instruction. Skipped only for that build. */
    TEST_ADD_CASE("ItLosBoxUsrMisc003", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
