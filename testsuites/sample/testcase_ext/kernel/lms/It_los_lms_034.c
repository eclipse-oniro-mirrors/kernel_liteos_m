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


#define LMS034_POOL_SIZE 2048
#define LMS034_ALLOC_SIZE 32

static UINT64 g_lms034Pool[LMS034_POOL_SIZE / sizeof(UINT64)];
static volatile UINT8 g_lms034Sink;

/* Summary: MemDeInit/MemInit/MemAlloc/MemFree(g_lms034Pool); expects OK. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT8 *memA = NULL;
    UINT8 *memB = NULL;
    UINT8 *memC = NULL;
    UINT8 *memD = NULL;

    (VOID)LOS_MemDeInit(g_lms034Pool);
    ret = LOS_MemInit(g_lms034Pool, LMS034_POOL_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    memA = (UINT8 *)LOS_MemAlloc(g_lms034Pool, LMS034_ALLOC_SIZE);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)memA, (UINTPTR)NULL, (UINTPTR)memA, EXIT);
    memB = (UINT8 *)LOS_MemAlloc(g_lms034Pool, LMS034_ALLOC_SIZE);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)memB, (UINTPTR)NULL, (UINTPTR)memB, EXIT);
    memC = (UINT8 *)LOS_MemAlloc(g_lms034Pool, LMS034_ALLOC_SIZE);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)memC, (UINTPTR)NULL, (UINTPTR)memC, EXIT);
    memD = (UINT8 *)LOS_MemAlloc(g_lms034Pool, LMS034_ALLOC_SIZE);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)memD, (UINTPTR)NULL, (UINTPTR)memD, EXIT);

    LOS_LmsAddrProtect((UINTPTR)memA + 8, (UINTPTR)memA + 16);
    memA[12] = 0x55;
    LMS_FEED_WDT();
    LOS_LmsAddrDisableProtect((UINTPTR)memA + 8, (UINTPTR)memA + 16);

    ret = LOS_MemFree(g_lms034Pool, memB);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    g_lms034Sink = memB[0];
    LMS_FEED_WDT();
    g_lms034Sink = memB[1];
    LMS_FEED_WDT();

    g_lms034Sink = *(UINT8 *)g_lms034Pool;
    LMS_FEED_WDT();

    LOS_LmsAddrProtect((UINTPTR)memD, (UINTPTR)memD + 16);
    ret = LOS_MemFree(g_lms034Pool, memD);
    LMS_FEED_WDT();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MemFree(g_lms034Pool, memA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemFree(g_lms034Pool, memC);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    (VOID)LOS_MemDeInit(g_lms034Pool);
    return LOS_OK;
}

VOID ItLosLms034(void)
{
    TEST_ADD_CASE("ItLosLms034", TestCase, TEST_LOS, TEST_FN_KERNELEXT_LMS, TEST_LEVEL1, TEST_FUNCTION);
}
