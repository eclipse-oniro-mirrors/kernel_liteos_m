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


#define LMS032_EXTRA_POOL_SIZE 128
#define LMS032_EXTRA_POOL_CNT  60
/* 4 KB pool is too small for the 1024-byte alloc under bestfit + slab + MEM_TASK_STAT */
#define LMS032_HEAP_SIZE       8192

static UINT8 g_lms032Pool[LMS032_EXTRA_POOL_SIZE];
static UINT8 g_lms032Extra[LMS032_EXTRA_POOL_CNT][LMS032_EXTRA_POOL_SIZE];
static UINT64 g_lms032Heap[LMS032_HEAP_SIZE / sizeof(UINT64)];

/* Summary: MemDeInit/MemInit/MemAlloc/MemFree(g_lms032Heap); expects OK, realSize!=0. */
static UINT32 TestCase(VOID)
{
    UINT32 i;
    UINT32 ret;
    UINT32 realSize;
    UINT32 added = 0;
    UINT32 realSize2;
    VOID *ptr = NULL;
    VOID *ptr2 = NULL;
    VOID *ptrBig = NULL;

    ret = LOS_LmsAddCheckPool(NULL, LMS032_EXTRA_POOL_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    realSize = LOS_LmsAddCheckPool(g_lms032Pool, LMS032_EXTRA_POOL_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(realSize, 0, realSize, EXIT);

    realSize2 = LOS_LmsAddCheckPool(g_lms032Pool, LMS032_EXTRA_POOL_SIZE);
    ICUNIT_GOTO_EQUAL(realSize2, realSize, realSize2, EXIT);

    LOS_LmsDelCheckPool(g_lms032Extra[0]);
    LOS_LmsDelCheckPool(NULL);

    for (i = 0; i < LMS032_EXTRA_POOL_CNT; i++) {
        ret = LOS_LmsAddCheckPool(g_lms032Extra[i], LMS032_EXTRA_POOL_SIZE);
        if (ret == 0) {
            break;
        }
        added++;
    }
    ICUNIT_GOTO_NOT_EQUAL(added, 0, added, EXIT);

    (VOID)LOS_MemDeInit(g_lms032Heap);
    ret = LOS_MemInit(g_lms032Heap, LMS032_HEAP_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ptr = LOS_MemAlloc(g_lms032Heap, 64);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)ptr, (UINTPTR)NULL, (UINTPTR)ptr, EXIT);
    ptr2 = LOS_MemAlloc(g_lms032Heap, 64);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)ptr2, (UINTPTR)NULL, (UINTPTR)ptr2, EXIT);
    (VOID)memset_s(ptr, 64, 0x5A, 64);

    ptrBig = LOS_MemAlloc(g_lms032Heap, LMS032_HEAP_SIZE / 4);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)ptrBig, (UINTPTR)NULL, (UINTPTR)ptrBig, EXIT);
    ret = LOS_MemFree(g_lms032Heap, ptrBig);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ptrBig = LOS_MemAllocAlign(g_lms032Heap, 64, 64);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)ptrBig, (UINTPTR)NULL, (UINTPTR)ptrBig, EXIT);
    ret = LOS_MemFree(g_lms032Heap, ptrBig);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MemFree(g_lms032Heap, ptr2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemFree(g_lms032Heap, ptr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_MemDeInit(g_lms032Heap);

EXIT:
    (VOID)LOS_MemDeInit(g_lms032Heap);
    LOS_LmsDelCheckPool(g_lms032Pool);
    for (i = 0; i < added; i++) {
        LOS_LmsDelCheckPool(g_lms032Extra[i]);
    }
    return LOS_OK;
}

VOID ItLosLms032(void)
{
    TEST_ADD_CASE("ItLosLms032", TestCase, TEST_LOS, TEST_FN_KERNELEXT_LMS, TEST_LEVEL1, TEST_FUNCTION);
}
