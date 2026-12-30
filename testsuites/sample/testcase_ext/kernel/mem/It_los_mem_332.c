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

#ifdef LOSCFG_MEM_MUL_POOL_ALLOC

/* Summary: LOS_MulPoolRealloc with an unregistered hook (ptr != NULL); expects NULL and LOS_NOK. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    VOID *ptr = NULL;
    STATIC UINT8 outBuf[16] = {0};


    ptr = LOS_MulPoolAlloc(64);
    ICUNIT_GOTO_EQUAL((UINTPTR)ptr, (UINTPTR)NULL, (UINTPTR)ptr, EXIT);

    ptr = LOS_MulPoolRealloc((VOID *)outBuf, 64);
    ICUNIT_GOTO_EQUAL((UINTPTR)ptr, (UINTPTR)NULL, (UINTPTR)ptr, EXIT);

    ret = LOS_MulPoolShrink();
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

    ret = LOS_MulPoolFree((VOID *)outBuf);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

    return LOS_OK;

EXIT:
    return LOS_OK;
}

#endif /* LOSCFG_MEM_MUL_POOL_ALLOC */

VOID ItLosMem332(VOID)
{
#ifdef LOSCFG_MEM_MUL_POOL_ALLOC
    TEST_ADD_CASE("ItLosMem332", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
