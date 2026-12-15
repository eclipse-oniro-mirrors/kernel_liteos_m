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
#include "los_ld_elflib.h"
#include "It_los_dynload.h"
#include "asm/memmap_config.h"
#include "los_ld_dllib_pri.h"

/* Complex payload boundaries: exercises .rodata (string/numeric tables) +
 * .data/.bss state in SPLIT mode. */
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
extern INT32 LOS_DlModuleCall(INT32 (*pFun)(INT32, INT32), UINTPTR gotBase, INT32 arg0, INT32 arg1);
#endif

extern const CHAR __dynld_complex_static_so;
extern const CHAR __dynld_complex_static_so_end;

/* 用例简要描述: SPLIT 模式加载复杂 payload（rodata/data/text 交叉引用）并验证行为 */
STATIC UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 len;
    UINT32 result;
    INT32 (*pFunMix)(INT32, INT32) = NULL;
    INT32 (*pFunState)(INT32) = NULL;
    INT32 (*pFunBusy)(VOID) = NULL;
    const char *(*pFunName)(INT32) = NULL;
    VOID *testHandle = NULL;
    LD_MEM_CFG_S cfg = {0};

    len = (UINT32)(&__dynld_complex_static_so_end - &__dynld_complex_static_so);

    cfg.regionNum = 2; /* 2:TEXT + DATA */
    cfg.regionList[0].type = LD_MEM_TYPE_TEXT;
    cfg.regionList[0].address = DYNLOAD_KERNEL_TEXT_START;
    cfg.regionList[0].size = DYNLOAD_KERNEL_TEXT_SIZE;
    cfg.regionList[1].type = LD_MEM_TYPE_DATA;
    cfg.regionList[1].address = DYNLOAD_KERNEL_DATA_START;
    cfg.regionList[1].size = DYNLOAD_KERNEL_DATA_SIZE;
    ret = LOS_ModuleSizeGet(&__dynld_complex_static_so, len, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    testHandle = LOS_MemLoadStatic("dynld_complex_static.so", strlen("dynld_complex_static.so"),
                                   &__dynld_complex_static_so, len, &cfg);
    ICUNIT_ASSERT_NOT_EQUAL(testHandle, NULL, testHandle);

    /* .text -> .rodata numeric table + .data state + .rodata string, all in
     * one call: the split regions must resolve every cross-reference. */
    pFunMix = (INT32 (*)(INT32, INT32))LOS_FindSymByName(testHandle, "complex_mix");
    ICUNIT_GOTO_NOT_EQUAL(pFunMix, NULL, pFunMix, EXIT);
    result = LOS_DlModuleCall(pFunMix, DYNLOAD_KERNEL_DATA_START, 3, 10); // 3:table idx 10:state delta
    ICUNIT_GOTO_NOT_EQUAL(result, 0, result, EXIT);

    /* .data state persists across calls (GOT-resolved slot in the data region) */
    pFunState = (INT32 (*)(INT32))LOS_FindSymByName(testHandle, "state_advance");
    ICUNIT_GOTO_NOT_EQUAL(pFunState, NULL, pFunState, EXIT);
    ret = (UINT32)LOS_DlModuleCall((INT32 (*)(INT32, INT32))pFunState, DYNLOAD_KERNEL_DATA_START, 5, 0); // 5:delta 0:unused
    ICUNIT_GOTO_EQUAL(ret, (UINT32)(100 + 10 + 5), ret, EXIT); // 100:initial + deltas

    pFunBusy = (INT32 (*)(VOID))LOS_FindSymByName(testHandle, "state_busy");
    ICUNIT_GOTO_NOT_EQUAL(pFunBusy, NULL, pFunBusy, EXIT);
    result = LOS_DlModuleCall((INT32 (*)(INT32, INT32))pFunBusy, DYNLOAD_KERNEL_DATA_START, 0, 0); // 0:unused args
    ICUNIT_GOTO_EQUAL(result, 2, result, EXIT); // 2:state_advance calls so far

    /* .rodata string pool: first char of name[3] */
    pFunName = (const char *(*)(INT32))LOS_FindSymByName(testHandle, "tbl_lookup");
    ICUNIT_GOTO_NOT_EQUAL(pFunName, NULL, pFunName, EXIT);
    ret = (UINT32)((const char *)LOS_DlModuleCall((INT32 (*)(INT32, INT32))pFunName, DYNLOAD_KERNEL_DATA_START, 3, 0))[0];
    ICUNIT_GOTO_EQUAL(ret, (UINT32)'d', ret, EXIT); // names[3]="delta"

EXIT:
    ret = LOS_ModuleUnload(testHandle);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosDynload022(VOID)
{
    TEST_ADD_CASE("ItLosDynload022", TestCase, TEST_LOS, TEST_DYNLOAD, TEST_LEVEL1, TEST_FUNCTION);
}
