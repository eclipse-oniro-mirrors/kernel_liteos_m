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


#include "osTest.h"
#include "It_los_lms.h"

#define LMS039_POOL_SIZE  128
#define LMS039_BUF_SIZE   512
#define LMS039_POOL_B_OFF 144

static UINT64 g_lms039Buf[LMS039_BUF_SIZE / sizeof(UINT64)];

/* Summary: LmsAddCheckPool((VOID *); expects retA!=0. */
static UINT32 TestCase(VOID)
{
    UINT32 retA;
    UINT32 retB;
    UINTPTR poolA = (UINTPTR)g_lms039Buf;
    UINTPTR poolB = (UINTPTR)g_lms039Buf + LMS039_POOL_B_OFF;

    retA = LOS_LmsAddCheckPool((VOID *)poolA, LMS039_POOL_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(retA, 0, retA, EXIT);
    retB = LOS_LmsAddCheckPool((VOID *)poolB, LMS039_POOL_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(retB, 0, retB, EXIT);

    (VOID)memset((VOID *)(poolA + LMS039_POOL_SIZE + 8), 0x55,
        LMS039_POOL_B_OFF - LMS039_POOL_SIZE - 8 + 16);

EXIT:
    LOS_LmsDelCheckPool((VOID *)poolB);
    LOS_LmsDelCheckPool((VOID *)poolA);
    return LOS_OK;
}

VOID ItLosLms039(void)
{
    TEST_ADD_CASE("ItLosLms039", TestCase, TEST_LOS, TEST_FN_KERNELEXT_LMS, TEST_LEVEL1, TEST_FUNCTION);
}
