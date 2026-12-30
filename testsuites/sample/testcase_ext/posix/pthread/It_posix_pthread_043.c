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

#include "It_posix_pthread.h"
#include "los_mux.h"
#include "los_memory.h"

/* Summary: MemTotalUsedGet(m_aucSysMem0); expects created!=0. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 dret;
    UINT32 i;
    UINT32 created = 0;
    UINT32 memUsedBefore;
    UINT32 memUsedAfter;
    pthread_cond_t cond;
    UINT32 muxHandles[LOSCFG_BASE_IPC_MUX_LIMIT];

    for (i = 0; i < LOSCFG_BASE_IPC_MUX_LIMIT; i++) {
        ret = (INT32)LOS_MuxCreate(&muxHandles[i]);
        if (ret != LOS_OK) {
            break;
        }
        created++;
    }
    ICUNIT_ASSERT_NOT_EQUAL(created, 0, created);

    memUsedBefore = LOS_MemTotalUsedGet(m_aucSysMem0);

    {
        VOID *probeP = malloc(64);
        dprintf("[Pthread043] poolProbe m0=%p malloc64=%p insideM0=%d\n",
                (VOID *)m_aucSysMem0, probeP,
                (((UINTPTR)probeP > (UINTPTR)m_aucSysMem0) &&
                 ((UINTPTR)probeP < ((UINTPTR)m_aucSysMem0 + 0x80000))) ? 1 : 0);
        free(probeP);
    }

    (VOID)memset_s(&cond, sizeof(cond), 0, sizeof(cond));
    ret = pthread_cond_init(&cond, NULL);
    dprintf("[Pthread043] cond_init ret=%d (mux pool exhausted)\n", ret);
    if (ret == 0) {
        dret = pthread_cond_destroy(&cond);
        dprintf("[Pthread043] cond_destroy ret=%d\n", dret);
    }

    memUsedAfter = LOS_MemTotalUsedGet(m_aucSysMem0);
    dprintf("[Pthread043] leaked cond.mutex=%p insideM0=%d\n", cond.mutex,
            (((UINTPTR)cond.mutex > (UINTPTR)m_aucSysMem0) &&
             ((UINTPTR)cond.mutex < ((UINTPTR)m_aucSysMem0 + 0x80000))) ? 1 : 0);
    dprintf("[Pthread043] memUsed before=%u after=%u delta=%d (expect 0)\n",
            memUsedBefore, memUsedAfter, (INT32)(memUsedAfter - memUsedBefore));

    ICUNIT_GOTO_EQUAL(memUsedAfter, memUsedBefore, memUsedAfter, EXIT);

EXIT:
    for (i = 0; i < created; i++) {
        (VOID)LOS_MuxDelete(muxHandles[i]);
    }
    return LOS_OK;
}

VOID ItPosixPthread043(VOID)
{
    TEST_ADD_CASE("ItPosixPthread043", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
