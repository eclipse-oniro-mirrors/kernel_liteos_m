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
#if defined(LOSCFG_KERNEL_MEM_SLAB_EXTENTION)
#include "los_slab_pri.h"
#endif

#define MEM_SLAB_PROBE_COUNT   4
#define MEM_SLAB_PROBE_SIZE    36

/* Summary: MemTotalUsedGet/MemInfoGet(m_aucSysMem0); expects i!=0. */
static UINT32 Testcase(VOID)
{
    VOID *ptrs[MEM_SLAB_PROBE_COUNT];
    UINT32 i;
    UINT32 usedBefore;
    UINT32 usedAfter;
    LOS_MEM_POOL_STATUS infoBefore = {0};
    LOS_MEM_POOL_STATUS infoAfter = {0};
#if defined(LOSCFG_KERNEL_MEM_SLAB_EXTENTION)
    UINT32 slabUsedBefore = 0;
    UINT32 slabUsedAfter = 0;
    LosSlabStatus slabBefore = {0};
    LosSlabStatus slabAfter = {0};
#endif

    for (i = 0; i < MEM_SLAB_PROBE_COUNT; i++) {
        ptrs[i] = NULL;
    }

    usedBefore = LOS_MemTotalUsedGet(m_aucSysMem0);
    (VOID)memset_s(&infoBefore, sizeof(infoBefore), 0, sizeof(infoBefore));
    (VOID)LOS_MemInfoGet(m_aucSysMem0, &infoBefore);
#if defined(LOSCFG_KERNEL_MEM_SLAB_EXTENTION)
    (VOID)OsSlabStatisticsGet(m_aucSysMem0, &slabBefore);
    slabUsedBefore = slabBefore.usedSize;
#endif

    for (i = 0; i < MEM_SLAB_PROBE_COUNT; i++) {
        ptrs[i] = malloc(MEM_SLAB_PROBE_SIZE);
        if (ptrs[i] == NULL) {
            break;
        }
    }
    ICUNIT_ASSERT_NOT_EQUAL(i, 0, i);

    usedAfter = LOS_MemTotalUsedGet(m_aucSysMem0);
    (VOID)memset_s(&infoAfter, sizeof(infoAfter), 0, sizeof(infoAfter));
    (VOID)LOS_MemInfoGet(m_aucSysMem0, &infoAfter);
#if defined(LOSCFG_KERNEL_MEM_SLAB_EXTENTION)
    (VOID)OsSlabStatisticsGet(m_aucSysMem0, &slabAfter);
    slabUsedAfter = slabAfter.usedSize;
#endif

    dprintf("[Mem333] TotalUsedGet before=%u after=%u delta=%d (the public API cannot see the slab-internal leak)\n",
            usedBefore, usedAfter, (INT32)(usedAfter - usedBefore));
    dprintf("[Mem333] InfoGet usedBlk before=%u after=%u\n",
            infoBefore.usedNodeNum, infoAfter.usedNodeNum);
#if defined(LOSCFG_KERNEL_MEM_SLAB_EXTENTION)
    dprintf("[Mem333] SlabStat usedSize before=%u after=%u delta=%d (the orphan API reports numbers but has no public callers, so the slab leak is not observable)\n",
            slabUsedBefore, slabUsedAfter, (INT32)(slabUsedAfter - slabUsedBefore));
#endif

    ICUNIT_ASSERT_NOT_EQUAL(usedAfter, usedBefore, usedAfter);

    return LOS_OK;
}

VOID ItLosMem333(VOID)
{
    TEST_ADD_CASE("ItLosMem333", Testcase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL0, TEST_FUNCTION);
}
