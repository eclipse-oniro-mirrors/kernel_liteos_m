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
#include "syscalls.h"
#include "It_los_boxA_usr_mem_util.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

#if (LOSCFG_BASE_MEM_NODE_SIZE_CHECK == 1)

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT8 level0;
    VOID *pool;
    VOID *ptr = NULL;
    UINT32 totalSize = 0;
    UINT32 availSize = 0;
    UINT8 stackByte;

    level0 = LOS_MemCheckLevelGet();

    ret = LOS_MemCheckLevelSet(LOS_MEM_CHECK_LEVEL_DISABLE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    pool = (VOID *)g_boxLocalPool[0];
    ret = LOS_MemNodeSizeCheck(pool, pool, &totalSize, &availSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MEMCHECK_DISABLED, ret, EXIT);

    ret = LOS_MemCheckLevelSet(LOS_MEM_CHECK_LEVEL_LOW);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MemNodeSizeCheck(NULL, pool, &totalSize, &availSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MEMCHECK_PARA_NULL, ret, EXIT);
    ret = LOS_MemNodeSizeCheck(pool, NULL, &totalSize, &availSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MEMCHECK_PARA_NULL, ret, EXIT);
    ret = LOS_MemNodeSizeCheck(pool, pool, NULL, &availSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MEMCHECK_PARA_NULL, ret, EXIT);
    ret = LOS_MemNodeSizeCheck(pool, pool, &totalSize, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MEMCHECK_PARA_NULL, ret, EXIT);

    ret = LOS_MemNodeSizeCheck(pool, (VOID *)&stackByte, &totalSize, &availSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MEMCHECK_OUTSIDE, ret, EXIT);

    ptr = LOS_MemAlloc(pool, 64);
    ICUNIT_GOTO_NOT_EQUAL((UINT32)(ptr == NULL), TRUE, 0, EXIT);

    ret = LOS_MemNodeSizeCheck(pool, ptr, &totalSize, &availSize);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL((totalSize >= 64), TRUE, totalSize, EXIT);
    ICUNIT_GOTO_EQUAL((availSize <= totalSize), TRUE, availSize, EXIT);

    (VOID)LOS_MemFree(pool, ptr);

EXIT:
    (VOID)LOS_MemCheckLevelSet(level0);
    return LOS_OK;
}

#else

static UINT32 TestCase(VOID)
{
    return LOS_OK;
}

#endif

VOID ItLosBoxUsrMemApi010(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrMemApi010", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
