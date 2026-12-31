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

#include "osTest.h"
#include "It_los_pm.h"
#include "los_pm.h"
#include "los_memory.h"

#define PM007_LOCK_MAX      0xFFFFU
#define PM007_NAME_A        "pmLeakA"
#define PM007_NAME_B        "pmLeakB"

/* Summary: PmLockRequest/PmLockRelease(PM007_NAME_A); expects held!=0. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 held = 0;
    UINT32 i;
    UINT32 reqRetB;
    UINT32 memUsedBefore;
    UINT32 memUsedAfter;

    memUsedBefore = LOS_MemTotalUsedGet(m_aucSysMem0);

    for (i = 0; i <= PM007_LOCK_MAX; i++) {
        ret = LOS_PmLockRequest(PM007_NAME_A);
        if (ret != LOS_OK) {
            break;
        }
        held++;
    }
    ICUNIT_ASSERT_NOT_EQUAL(held, 0, held);
    dprintf("[Pm007] lockA held=%u, fill-stop ret=0x%x\n", held, ret);

    reqRetB = LOS_PmLockRequest(PM007_NAME_B);
    dprintf("[Pm007] lockB req ret=0x%x (expect error, no residue)\n", reqRetB);

    for (i = 0; i < held; i++) {
        ret = LOS_PmLockRelease(PM007_NAME_A);
        if (ret != LOS_OK) {
            break;
        }
    }

    memUsedAfter = LOS_MemTotalUsedGet(m_aucSysMem0);
    dprintf("[Pm007] memUsed before=%u after=%u delta=%d (expect 0)\n",
            memUsedBefore, memUsedAfter, (INT32)(memUsedAfter - memUsedBefore));

    ICUNIT_ASSERT_EQUAL(memUsedAfter, memUsedBefore, memUsedAfter);

    return LOS_OK;
}

VOID ItLosPm007(VOID)
{
    TEST_ADD_CASE("ItLosPm007", Testcase, TEST_LOS, TEST_FN_KERNELEXT_POWER, TEST_LEVEL0, TEST_FUNCTION);
}
