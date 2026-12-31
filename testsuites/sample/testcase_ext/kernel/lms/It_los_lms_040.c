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

#define LMS040_SMALL_POOL_SIZE 64
#define LMS040_EXTRA_POOL_SIZE 128
#define LMS040_EXTRA_POOL_CNT  60

static UINT8 g_lms040Small[LMS040_SMALL_POOL_SIZE];
static UINT8 g_lms040Extra[LMS040_EXTRA_POOL_CNT][LMS040_EXTRA_POOL_SIZE];
static volatile UINT8 g_lms040Sink;

/* Summary: LmsAddCheckPool(g_lms040Small); expects OK, filled!=0. */
static UINT32 TestCase(VOID)
{
    UINT32 i;
    UINT32 ret;
    UINT32 filled = 0;

    ret = LOS_LmsAddCheckPool(g_lms040Small, LMS040_SMALL_POOL_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    g_lms040Sink = g_lms040Small[0];

    for (i = 0; i < LMS040_EXTRA_POOL_CNT; i++) {
        ret = LOS_LmsAddCheckPool(g_lms040Extra[i], LMS040_EXTRA_POOL_SIZE);
        if (ret == 0) {
            break;
        }
        filled++;
    }
    ICUNIT_GOTO_NOT_EQUAL(filled, 0, filled, EXIT);
    ICUNIT_GOTO_EQUAL(i, filled, i, EXIT);

    ret = LOS_LmsAddCheckPool(g_lms040Extra[filled], LMS040_EXTRA_POOL_SIZE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    LOS_LmsDelCheckPool(g_lms040Small);
    ret = LOS_LmsAddCheckPool(g_lms040Extra[filled], LMS040_EXTRA_POOL_SIZE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    LOS_LmsDelCheckPool(g_lms040Extra[filled]);
    for (i = 0; i < filled; i++) {
        LOS_LmsDelCheckPool(g_lms040Extra[i]);
    }
    LOS_LmsDelCheckPool(g_lms040Small);
    return LOS_OK;
}

VOID ItLosLms040(void)
{
    TEST_ADD_CASE("ItLosLms040", TestCase, TEST_LOS, TEST_FN_KERNELEXT_LMS, TEST_LEVEL1, TEST_FUNCTION);
}
