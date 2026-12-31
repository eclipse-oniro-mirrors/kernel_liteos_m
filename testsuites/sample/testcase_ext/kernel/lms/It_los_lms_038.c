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

#include "osTest.h"
#include "It_los_lms.h"


#define LMS038_POOL_SIZE 256
#define LMS038_PROT_OFF  160
#define LMS038_PROT_LEN  16
#define LMS038_READ_OFF  168

static UINT64 g_lms038Pool[LMS038_POOL_SIZE / sizeof(UINT64)];
static volatile UINT8 g_lms038Sink;

/* Summary: LmsAddrDisableProtect((UINTPTR); expects realSize!=0. */
static UINT32 TestCase(VOID)
{
    UINT32 realSize;

    realSize = LOS_LmsAddCheckPool(g_lms038Pool, LMS038_POOL_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(realSize, 0, realSize, EXIT);

    LOS_LmsAddrProtect((UINTPTR)g_lms038Pool + LMS038_PROT_OFF,
        (UINTPTR)g_lms038Pool + LMS038_PROT_OFF + LMS038_PROT_LEN);
    g_lms038Sink = *(UINT8 *)((UINTPTR)g_lms038Pool + LMS038_READ_OFF);

    LOS_LmsAddrDisableProtect((UINTPTR)g_lms038Pool,
        (UINTPTR)g_lms038Pool + LMS038_POOL_SIZE * 2);

    LOS_LmsAddrDisableProtect((UINTPTR)g_lms038Pool + LMS038_PROT_OFF,
        (UINTPTR)g_lms038Pool + LMS038_PROT_OFF + LMS038_PROT_LEN);

    LOS_LmsDelCheckPool(g_lms038Pool);
    g_lms038Sink = *(UINT8 *)((UINTPTR)g_lms038Pool + LMS038_READ_OFF);
    g_lms038Sink = *(UINT8 *)g_lms038Pool;

    return LOS_OK;

EXIT:
    LOS_LmsDelCheckPool(g_lms038Pool);
    return LOS_OK;
}

VOID ItLosLms038(void)
{
    TEST_ADD_CASE("ItLosLms038", TestCase, TEST_LOS, TEST_FN_KERNELEXT_LMS, TEST_LEVEL1, TEST_FUNCTION);
}
