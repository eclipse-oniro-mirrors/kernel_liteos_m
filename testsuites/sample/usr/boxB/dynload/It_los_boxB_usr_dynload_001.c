/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and in binary forms, with or without modification,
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
#include "asm/memmap_config.h"

extern const CHAR __dynld_static_so;
extern const CHAR __dynld_static_so_end;

STATIC UINT32 TestCase(VOID)
{
    UINT32 ret, len, result;
    INT32 (*pFunMulti)(INT32, INT32) = NULL;
    VOID *testHandle = NULL;
    LD_MEM_CFG_S cfg = {0};

    len = (UINT32)(&__dynld_static_so_end - &__dynld_static_so);

    cfg.regionNum = 1;
    cfg.regionList[0].type = LD_MEM_TYPE_ALL;
    cfg.regionList[0].address = DYNLOAD_BOXB_DATA_START;
    cfg.regionList[0].size = DYNLOAD_BOXB_DATA_SIZE;
    ret = LOS_ModuleSizeGet(&__dynld_static_so, len, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    testHandle = LOS_MemLoadStatic("dynld_static_boxb.so", strlen("dynld_static_boxb.so"),
                                   &__dynld_static_so, len, &cfg);
    ICUNIT_ASSERT_NOT_EQUAL(testHandle, NULL, testHandle);

    pFunMulti = (INT32 (*)(INT32, INT32))LOS_FindSymByName(testHandle, "static_multi");
    ICUNIT_GOTO_NOT_EQUAL(pFunMulti, NULL, pFunMulti, EXIT);
    result = pFunMulti(6, 7); // 6, 7 Input Parameter
    ICUNIT_GOTO_EQUAL(result, 42, result, EXIT); // 6 * 7

EXIT:
    ret = LOS_ModuleUnload(testHandle);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosBoxBUsrDynload001(VOID)
{
    TEST_ADD_CASE("ItLosBoxBUsrDynload001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
