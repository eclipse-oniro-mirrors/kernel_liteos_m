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

#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_BASE_MEM_NODE_INTEGRITY_CHECK)

#define MEM_TC329_POOL_SIZE     0x1000
#define MEM_TC329_FOREIGN_ADDR  0xC0000000U


/* Summary: MemPoolInit/MemIntegrityCheck/MemAlloc/MemFree(g_memTcPoolA); expects OK, ptr!=NULL. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 size;
    VOID *ptr = NULL;
    LosMultipleDlinkHead *dlink = NULL;
    LOS_DL_LIST *list0 = NULL;
    LOS_DL_LIST *prevBackup = NULL;
    UINT32 corrupted = 0;

    ret = LOS_MemPoolInit(g_memTcPoolA, MEM_TC329_POOL_SIZE, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    dlink = (LosMultipleDlinkHead *)(VOID *)((UINTPTR)g_memTcPoolA + sizeof(TestMemPoolInfoBF));
    list0 = &dlink->listHead[0];

    prevBackup = list0->pstPrev;
    corrupted = 1;
    list0->pstPrev = (LOS_DL_LIST *)MEM_TC329_FOREIGN_ADDR;

    ret = LOS_MemIntegrityCheck(g_memTcPoolA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    list0->pstPrev = prevBackup;
    corrupted = 0;

    ret = LOS_MemIntegrityCheck(g_memTcPoolA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    size = 0x40;
    ptr = LOS_MemAlloc(g_memTcPoolA, size);
    ICUNIT_GOTO_NOT_EQUAL(ptr, NULL, 0, EXIT);
    ret = LOS_MemFree(g_memTcPoolA, ptr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ptr = NULL;

    ret = LOS_MemDeInit(g_memTcPoolA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    if (corrupted == 1) {
        list0->pstPrev = prevBackup;
    }
    if (ptr != NULL) {
        (VOID)LOS_MemFree(g_memTcPoolA, ptr);
        ptr = NULL;
    }
    (VOID)LOS_MemDeInit(g_memTcPoolA);
    return LOS_OK;
}

#endif /* LOSCFG_KERNEL_MEM_BESTFIT && LOSCFG_BASE_MEM_NODE_INTEGRITY_CHECK */

VOID ItLosMem329(VOID)
{
#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_BASE_MEM_NODE_INTEGRITY_CHECK)
    TEST_ADD_CASE("ItLosMem329", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
