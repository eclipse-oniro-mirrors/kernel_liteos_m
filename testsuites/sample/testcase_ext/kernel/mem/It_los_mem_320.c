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

#include "It_los_mem.h"

#ifdef LOSCFG_KERNEL_MEM_TLSF

#define MEM_TC320_GAP_USED_FLAG        0x80000000U
#define MEM_TC320_GAP_ALIGNED_FLAG     0x40000000U
#define MEM_TC320_TRY_MAX              16

/* Summary: MemAllocAlign/MemFree/MemIntegrityCheck(g_memPool); expects OK/LOS_NOK, ptr!=NULL. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 alignSize = 0x40;
    UINT32 allocSize = 0x20;
    UINT32 gapWord = 0;
    UINT32 gapBackup = 0;
    UINT32 corrupted = 0;
    UINT32 badGap[3] = {
        MEM_TC320_GAP_USED_FLAG | MEM_TC320_GAP_ALIGNED_FLAG,
        MEM_TC320_GAP_ALIGNED_FLAG | 6,
        MEM_TC320_GAP_ALIGNED_FLAG | 0xFFF0
    };
    VOID *ptr = NULL;
    VOID *keep[MEM_TC320_TRY_MAX] = {NULL};
    INT32 i;
    INT32 try = 0;
    INT32 keepCnt = 0;

    MemStart();

    MemInit();

    for (try = 0; try < MEM_TC320_TRY_MAX; try++) {
        ptr = LOS_MemAllocAlign(g_memPool, allocSize, alignSize);
        ICUNIT_GOTO_NOT_EQUAL(ptr, NULL, 0, EXIT);
        keep[keepCnt++] = ptr;
        gapWord = *((UINT32 *)((UINTPTR)ptr - sizeof(UINT32)));
        if ((gapWord & MEM_TC320_GAP_ALIGNED_FLAG) && !(gapWord & MEM_TC320_GAP_USED_FLAG)) {
            break;
        }
        ptr = NULL;
    }
    ICUNIT_GOTO_NOT_EQUAL(ptr, NULL, 0, EXIT);

    gapBackup = gapWord;

    corrupted = 1;
    *((UINT32 *)((UINTPTR)ptr - sizeof(UINT32))) = badGap[0];
    ret = LOS_MemFree(g_memPool, ptr);
    if (ret == LOS_OK) {
        keep[keepCnt - 1] = NULL;
        ptr = NULL;
    }
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

    *((UINT32 *)((UINTPTR)ptr - sizeof(UINT32))) = badGap[1];
    ret = LOS_MemFree(g_memPool, ptr);
    if (ret == LOS_OK) {
        keep[keepCnt - 1] = NULL;
        ptr = NULL;
    }
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

    *((UINT32 *)((UINTPTR)ptr - sizeof(UINT32))) = badGap[2];
    ret = LOS_MemFree(g_memPool, ptr);
    if (ret == LOS_OK) {
        keep[keepCnt - 1] = NULL;
        ptr = NULL;
    }
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

    *((UINT32 *)((UINTPTR)ptr - sizeof(UINT32))) = gapBackup;
    corrupted = 0;
    ret = LOS_MemFree(g_memPool, ptr);
    if (ret == LOS_OK) {
        keep[keepCnt - 1] = NULL;
        ptr = NULL;
    }
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MemIntegrityCheck(g_memPool);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    if ((corrupted == 1) && (ptr != NULL)) {
        *((UINT32 *)((UINTPTR)ptr - sizeof(UINT32))) = gapBackup;
    }
    for (i = 0; i < keepCnt; i++) {
        if (keep[i] != NULL) {
            (VOID)LOS_MemFree(g_memPool, keep[i]);
            keep[i] = NULL;
        }
    }
    MemFree();
    MemEnd();
    return LOS_OK;
}

#endif /* LOSCFG_KERNEL_MEM_TLSF */

VOID ItLosMem320(VOID)
{
#ifdef LOSCFG_KERNEL_MEM_TLSF
    TEST_ADD_CASE("ItLosMem320", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
