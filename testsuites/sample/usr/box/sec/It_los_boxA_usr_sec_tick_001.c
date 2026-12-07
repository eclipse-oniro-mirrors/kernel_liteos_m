/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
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
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

/* ItLosBoxUsrSecTick001 - LOS_GetCpuCycle user-address check.
 *
 * Runs in boxA USER mode. LOS_GetCpuCycle has no return value; when one of
 * its two output addresses is not writable it must write neither, so a
 * writable first output keeps its previous value. */

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_GetCpuCycle
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

static UINT32 TestCase(VOID)
{
    /* read-only storage: in flash, the box cannot write to it */
    static const UINT32 readOnlyCount = 0;
    UINT32 hi = 0x12345678U;
    UINT32 lo = 0;

    /* second output read-only: the first output must stay untouched */
    LOS_GetCpuCycle(&hi, (UINT32 *)(UINTPTR)&readOnlyCount);
    ICUNIT_ASSERT_EQUAL(hi, 0x12345678U, hi);

    /* first output read-only: the second output must stay untouched */
    LOS_GetCpuCycle((UINT32 *)(UINTPTR)&readOnlyCount, &lo);
    ICUNIT_ASSERT_EQUAL(lo, 0U, lo);

    /* both writable: both are written */
    LOS_GetCpuCycle(&hi, &lo);
    ICUNIT_ASSERT_NOT_EQUAL(hi, 0x12345678U, hi);

    return LOS_OK;
}

VOID ItLosBoxUsrSecTick001(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrSecTick001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
