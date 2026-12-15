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

/* Pointer payload boundaries: .data function-pointer tables, .rodata holding
 * a data pointer, recursion - GOT-heavy shapes in SPLIT mode. */
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
extern INT32 LOS_DlModuleCall(INT32 (*pFun)(INT32, INT32), UINTPTR gotBase, INT32 arg0, INT32 arg1);
#endif

extern const CHAR __dynld_ptr_static_so;
extern const CHAR __dynld_ptr_static_so_end;

/* 用例简要描述: SPLIT 模式加载指针密集 payload（函数表/跨段指针/递归）并验证行为 */
STATIC UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 len;
    UINT32 result;
    INT32 (*pFunStep)(INT32) = NULL;
    INT32 (*pFunTrack)(VOID) = NULL;
    INT32 (*pFunBind)(VOID) = NULL;
    INT32 (*pFunFib)(INT32) = NULL;
    VOID *testHandle = NULL;
    LD_MEM_CFG_S cfg = {0};

    len = (UINT32)(&__dynld_ptr_static_so_end - &__dynld_ptr_static_so);

    cfg.regionNum = 2; /* 2:TEXT + DATA */
    cfg.regionList[0].type = LD_MEM_TYPE_TEXT;
    cfg.regionList[0].address = DYNLOAD_KERNEL_TEXT_START;
    cfg.regionList[0].size = DYNLOAD_KERNEL_TEXT_SIZE;
    cfg.regionList[1].type = LD_MEM_TYPE_DATA;
    cfg.regionList[1].address = DYNLOAD_KERNEL_DATA_START;
    cfg.regionList[1].size = DYNLOAD_KERNEL_DATA_SIZE;
    ret = LOS_ModuleSizeGet(&__dynld_ptr_static_so, len, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    testHandle = LOS_MemLoadStatic("dynld_ptr_static.so", strlen("dynld_ptr_static.so"),
                                   &__dynld_ptr_static_so, len, &cfg);
    ICUNIT_ASSERT_NOT_EQUAL(testHandle, NULL, testHandle);

    /* .data function-pointer table: steps[x & 1] must resolve into the TEXT
     * region and call back into .text/.rodata. */
    pFunStep = (INT32 (*)(INT32))LOS_FindSymByName(testHandle, "node_step");
    ICUNIT_GOTO_NOT_EQUAL(pFunStep, NULL, pFunStep, EXIT);
    result = LOS_DlModuleCall((INT32 (*)(INT32, INT32))pFunStep, DYNLOAD_KERNEL_DATA_START, 4, 0); // 4:even -> steps[0]=plain_step: 4*2+1=9, base 10 -> 19
    ICUNIT_GOTO_EQUAL(result, 19, result, EXIT);

    /* .rodata holding a .bss address: *tracker == node_acc (9) */
    pFunTrack = (INT32 (*)(VOID))LOS_FindSymByName(testHandle, "node_track");
    ICUNIT_GOTO_NOT_EQUAL(pFunTrack, NULL, pFunTrack, EXIT);
    result = LOS_DlModuleCall((INT32 (*)(INT32, INT32))pFunTrack, DYNLOAD_KERNEL_DATA_START, 0, 0);
    ICUNIT_GOTO_EQUAL(result, 9, result, EXIT); // 9:node_acc after node_step(4)

    /* write a .text address into .bss and compare it back */
    pFunBind = (INT32 (*)(VOID))LOS_FindSymByName(testHandle, "node_bind");
    ICUNIT_GOTO_NOT_EQUAL(pFunBind, NULL, pFunBind, EXIT);
    result = LOS_DlModuleCall((INT32 (*)(INT32, INT32))pFunBind, DYNLOAD_KERNEL_DATA_START, 0, 0);
    ICUNIT_GOTO_EQUAL(result, 1, result, EXIT);

    /* recursion through the text region */
    pFunFib = (INT32 (*)(INT32))LOS_FindSymByName(testHandle, "node_fib");
    ICUNIT_GOTO_NOT_EQUAL(pFunFib, NULL, pFunFib, EXIT);
    result = LOS_DlModuleCall((INT32 (*)(INT32, INT32))pFunFib, DYNLOAD_KERNEL_DATA_START, 7, 0); // 7:fib(7)=13
    ICUNIT_GOTO_EQUAL(result, 13, result, EXIT);

EXIT:
    ret = LOS_ModuleUnload(testHandle);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosDynload023(VOID)
{
    TEST_ADD_CASE("ItLosDynload023", TestCase, TEST_LOS, TEST_DYNLOAD, TEST_LEVEL1, TEST_FUNCTION);
}
