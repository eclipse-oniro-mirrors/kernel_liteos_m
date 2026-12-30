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

#ifdef LOSCFG_KERNEL_MEM_BESTFIT_LITTLE
/* Summary: MemRealloc/MemFree/MemAlloc(pool); expects OK/LOS_NOK, p1!=NULL. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT8 *p1 = NULL;
    UINT8 *p2 = NULL;
    VOID *pool = LOSCFG_SYS_HEAP_ADDR;

    p1 = (UINT8 *)LOS_MemRealloc(pool, NULL, 0x40);
    ICUNIT_GOTO_NOT_EQUAL(p1, NULL, 0, EXIT);
    (VOID)memset_s(p1, 0x40, 0x5A, 0x40);
    ret = LOS_MemFree(pool, p1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p1 = NULL;

    p1 = (UINT8 *)LOS_MemAlloc(pool, 0x40);
    ICUNIT_GOTO_NOT_EQUAL(p1, NULL, 0, EXIT);
    p2 = (UINT8 *)LOS_MemRealloc(pool, p1, 0);
    ICUNIT_GOTO_EQUAL(p2, NULL, 0, EXIT);
    ret = LOS_MemFree(pool, p1);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);
    p1 = NULL;

    p1 = (UINT8 *)LOS_MemAlloc(pool, 0x100);
    ICUNIT_GOTO_NOT_EQUAL(p1, NULL, 0, EXIT);
    (VOID)memset_s(p1, 0x100, 0xB7, 0x100);
    p2 = (UINT8 *)LOS_MemRealloc(pool, p1, 0x40);
    ICUNIT_GOTO_NOT_EQUAL(p2, NULL, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)p2, (UINTPTR)p1, 0, EXIT);
    for (i = 0; i < 0x40; i++) { /* 0x40, cpySize = min(0x100, 0x40) */
        ICUNIT_GOTO_EQUAL(p2[i], 0xB7, i, EXIT);
    }
    ret = LOS_MemFree(pool, p2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p2 = NULL;
    p1 = NULL;

    p1 = (UINT8 *)LOS_MemAlloc(pool, 0x40);
    ICUNIT_GOTO_NOT_EQUAL(p1, NULL, 0, EXIT);
    (VOID)memset_s(p1, 0x40, 0xC3, 0x40);
    p2 = (UINT8 *)LOS_MemRealloc(pool, p1, 0x7FFFFFF0);
    ICUNIT_GOTO_EQUAL(p2, NULL, 0, EXIT);
    for (i = 0; i < 0x40; i++) {
        ICUNIT_GOTO_EQUAL(p1[i], 0xC3, i, EXIT);
    }
    ret = LOS_MemFree(pool, p1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    p1 = NULL;

EXIT:
    if (p1 != NULL) {
        (VOID)LOS_MemFree(pool, p1);
    }
    if (p2 != NULL) {
        (VOID)LOS_MemFree(pool, p2);
    }
    return LOS_OK;
}
#endif

VOID ItLosMem314(VOID)
{
#ifdef LOSCFG_KERNEL_MEM_BESTFIT_LITTLE
    TEST_ADD_CASE("ItLosMem314", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
