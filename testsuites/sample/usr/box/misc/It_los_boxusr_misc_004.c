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

/* ItLosBoxUsrMisc004 - FPU register survival (migrated from the boxA demo
 * smoke family): the values must live in S registers across the syscall
 * and the task switch (PendSV saves S0-S31 + FPSCR). State loss shows up
 * as a wrong result. */

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

static UINT32 TestCase(VOID)
{
    float fa = 1.5f;
    float fb = 2.25f;
    int i;
    UINT32 fails = 0;

    for (i = 0; i < 2; i++) {
        fa = fa * fb + 0.5f;          /* 3.875, then 9.21875 */
        LOS_TaskDelay(1);             /* syscall + task switch */
    }
    fa = fa * 2.0f + 0.125f;          /* 18.5625 */
    if (!((fa > 18.56f) && (fa < 18.57f))) {
        fails++;
        dprintf("FPU test FAIL\n");
    }
    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxUsrMisc004(VOID)
{
#ifndef LOSCFG_ARCH_FPU_DISABLE
    /* Needs a live FPU: with LOSCFG_ARCH_FPU_DISABLE mstatus.FS stays off and
     * the first float store traps as an illegal instruction (HI3322). */
    TEST_ADD_CASE("ItLosBoxUsrMisc004", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
