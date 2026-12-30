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
#include "los_membox.h"

#ifdef LOSCFG_KERNEL_MEMBOX
#define MEMBOX_TC310_BLK_SIZE   0x20
#define MEMBOX_TC310_MAX_BLKS   3

#ifdef LOSCFG_KERNEL_MEMBOX_STATIC
#define MEMBOX_TC310_POOL_SIZE      LOS_MEMBOX_SIZE(MEMBOX_TC310_BLK_SIZE, MEMBOX_TC310_MAX_BLKS)
#define MEMBOX_TC310_EXP_BLK_SIZE   LOS_MEMBOX_ALIGNED(MEMBOX_TC310_BLK_SIZE + OS_MEMBOX_NODE_HEAD_SIZE)
#else
#define MEMBOX_TC310_POOL_SIZE      (MEMBOX_TC310_BLK_SIZE * MEMBOX_TC310_MAX_BLKS)
#define MEMBOX_TC310_EXP_BLK_SIZE   MEMBOX_TC310_BLK_SIZE
#endif

STATIC UINT8 g_memboxPoolTC310[MEMBOX_TC310_POOL_SIZE] __attribute__((aligned(8)));
STATIC UINT8 g_memboxOutTC310[0x40] __attribute__((aligned(8)));

/* Summary: MemboxInit/MemboxStatisticsGet/MemboxAlloc; expects OK/LOS_NOK/NULL, maxBlk=MEMBOX_TC310_MAX_BLKS. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 maxBlk;
    UINT32 blkCnt;
    UINT32 blkSize;
    UINT32 i;
    VOID *blocks[MEMBOX_TC310_MAX_BLKS] = {NULL};

    ret = LOS_MemboxInit(g_memboxPoolTC310, MEMBOX_TC310_POOL_SIZE, MEMBOX_TC310_BLK_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MemboxStatisticsGet(g_memboxPoolTC310, NULL, &blkCnt, &blkSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

    ret = LOS_MemboxStatisticsGet(g_memboxPoolTC310, &maxBlk, &blkCnt, &blkSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(maxBlk, MEMBOX_TC310_MAX_BLKS, maxBlk, EXIT);
    ICUNIT_GOTO_EQUAL(blkCnt, 0, blkCnt, EXIT);
    ICUNIT_GOTO_EQUAL(blkSize, MEMBOX_TC310_EXP_BLK_SIZE, blkSize, EXIT);

    for (i = 0; i < MEMBOX_TC310_MAX_BLKS; i++) {
        blocks[i] = LOS_MemboxAlloc(g_memboxPoolTC310);
        ICUNIT_GOTO_NOT_EQUAL(blocks[i], NULL, i, EXIT);
        (VOID)memset_s(blocks[i], MEMBOX_TC310_BLK_SIZE, 0xA5, MEMBOX_TC310_BLK_SIZE);
    }

    ICUNIT_GOTO_EQUAL(LOS_MemboxAlloc(g_memboxPoolTC310), NULL, 0, EXIT);

    ret = LOS_MemboxStatisticsGet(g_memboxPoolTC310, &maxBlk, &blkCnt, &blkSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(blkCnt, MEMBOX_TC310_MAX_BLKS, blkCnt, EXIT);

    ret = LOS_MemboxFree(g_memboxPoolTC310, blocks[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    blocks[0] = NULL;

    blocks[0] = LOS_MemboxAlloc(g_memboxPoolTC310);
    ICUNIT_GOTO_NOT_EQUAL(blocks[0], NULL, 0, EXIT);

    ret = LOS_MemboxStatisticsGet(g_memboxPoolTC310, &maxBlk, &blkCnt, &blkSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(blkCnt, MEMBOX_TC310_MAX_BLKS, blkCnt, EXIT);

    ret = LOS_MemboxFree(g_memboxPoolTC310, blocks[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemboxFree(g_memboxPoolTC310, blocks[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);
    blocks[0] = NULL;

    ret = LOS_MemboxFree(g_memboxPoolTC310, (VOID *)(g_memboxOutTC310 + 8));
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);
    ret = LOS_MemboxStatisticsGet(g_memboxPoolTC310, &maxBlk, &blkCnt, &blkSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(blkCnt, MEMBOX_TC310_MAX_BLKS - 1, blkCnt, EXIT);

    LOS_ShowBox(g_memboxPoolTC310);
    LOS_ShowBox(NULL);

EXIT:
    for (i = 0; i < MEMBOX_TC310_MAX_BLKS; i++) {
        if (blocks[i] != NULL) {
            (VOID)LOS_MemboxFree(g_memboxPoolTC310, blocks[i]);
            blocks[i] = NULL;
        }
    }
    return LOS_OK;
}
#endif

VOID ItLosMem310(VOID)
{
#ifdef LOSCFG_KERNEL_MEMBOX
    TEST_ADD_CASE("ItLosMem310", TestCase, TEST_LOS, TEST_FN_KERNEL_MEMBOX, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
