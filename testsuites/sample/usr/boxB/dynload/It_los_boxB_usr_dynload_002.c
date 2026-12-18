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

/* STATIC payload boundaries (R0 .COMMON_TEXT, readable from every box).
 * Split load into boxB's own planned text/data regions. */
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
extern INT32 LOS_DlModuleCall(INT32 (*pFun)(INT32, INT32), UINTPTR gotBase, INT32 arg0, INT32 arg1);
#endif

extern const CHAR __dynld_ptr_static_so;
extern const CHAR __dynld_ptr_static_so_end;

/* 用例简要描述: boxB 用户态 SPLIT 模式加载指针密集 payload 并验证函数表调用 */
STATIC UINT32 TestCase(VOID)
{
    UINT32 ret, len, result;
    INT32 (*pFunStep)(INT32) = NULL;
    INT32 (*pFunFib)(INT32) = NULL;
    VOID *testHandle = NULL;
    LD_MEM_CFG_S cfg = {0};

    len = (UINT32)(&__dynld_ptr_static_so_end - &__dynld_ptr_static_so);

#ifdef LOSCFG_DYNLOAD_XIP
    cfg.regionNum = 1; /* 1: DATA region only, code stays in flash */
    cfg.regionList[0].type = LD_MEM_TYPE_DATA;
    cfg.regionList[0].address = DYNLOAD_BOXB_DATA_START;
    cfg.regionList[0].size = DYNLOAD_BOXB_DATA_SIZE;
#else
    cfg.regionNum = 2; /* 2:TEXT + DATA */
    cfg.regionList[0].type = LD_MEM_TYPE_TEXT;
    cfg.regionList[0].address = DYNLOAD_BOXB_TEXT_START;
    cfg.regionList[0].size = DYNLOAD_BOXB_TEXT_SIZE;
    cfg.regionList[1].type = LD_MEM_TYPE_DATA;
    cfg.regionList[1].address = DYNLOAD_BOXB_DATA_START;
    cfg.regionList[1].size = DYNLOAD_BOXB_DATA_SIZE;
#endif
    ret = LOS_ModuleSizeGet(&__dynld_ptr_static_so, len, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    testHandle = LOS_MemLoadStatic("dynld_ptr_boxb.so", strlen("dynld_ptr_boxb.so"),
                                   &__dynld_ptr_static_so, len, &cfg);
    ICUNIT_ASSERT_NOT_EQUAL(testHandle, NULL, testHandle);

    pFunStep = (INT32 (*)(INT32))LOS_FindSymByName(testHandle, "node_step");
    ICUNIT_GOTO_NOT_EQUAL(pFunStep, NULL, pFunStep, EXIT);
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
    result = LOS_DlModuleCall((INT32 (*)(INT32, INT32))pFunStep, DYNLOAD_BOXB_DATA_START, 5, 0); // 5:odd -> steps[1]=weight_pick: weights[1]=3, base 10 -> 13
#else
    result = pFunStep(5);
#endif
    ICUNIT_GOTO_EQUAL(result, 13, result, EXIT);

    pFunFib = (INT32 (*)(INT32))LOS_FindSymByName(testHandle, "node_fib");
    ICUNIT_GOTO_NOT_EQUAL(pFunFib, NULL, pFunFib, EXIT);
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
    result = LOS_DlModuleCall((INT32 (*)(INT32, INT32))pFunFib, DYNLOAD_BOXB_DATA_START, 6, 0); // 6:fib(6)=8
#else
    result = pFunFib(6);
#endif
    ICUNIT_GOTO_EQUAL(result, 8, result, EXIT);

EXIT:
    ret = LOS_ModuleUnload(testHandle);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosBoxBUsrDynload002(VOID)
{
    TEST_ADD_CASE("ItLosBoxBUsrDynload002", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
