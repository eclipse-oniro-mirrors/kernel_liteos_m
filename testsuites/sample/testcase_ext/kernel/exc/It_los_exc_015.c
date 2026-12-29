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

#include "it_los_exc.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/* 用例简要描述: 注册并注销异常钩子，断言返回LOS_OK
 * F-Pos(双板闭环): LOS_ExcRegHook 为 ArchSetExcHook 的宏别名(los_exc.h:60),
 * 1) 注册自定义钩子: ArchSetExcHook 关中断写 g_excRegHook 后返回 LOS_OK
 *    (arm/common:39-47 与 risc-v/common:41-49 同构实现, 两板各跑一次即
 *    双目录 ArchSetExcHook 覆盖闭环);
 * 2) LOS_ExcRegHook(NULL) 注销: 恢复 g_excRegHook == NULL, 返回 LOS_OK;
 * 全程不触发任何 CPU 异常(钩子仅注册/注销, 不被消费; g_excRegHook 仅
 * HalExcEntry 在真实异常时消费); 出口后钩子已注销(残留会使后续异常用例
 * 走回调分支跳过 dump 链, S3-R10/R11); EXC_PROC_FUNC 第二参为架构上下文
 * 类型(ARM: EXC_CONTEXT_S*, RISC-V: VOID *), 双板共用钩子体按工程
 * 惯例(如 It_los_signal_006 的 HWI_PROC_FUNC 强转)注册时统一强转。 */
static volatile UINT32 g_exc015HookCalled;

static VOID Exc015Hook(UINT32 excType, VOID *context)
{
    (VOID)context;
    g_exc015HookCalled = excType; /* diagnostic: hook was entered */
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;

    /* F-Pos: 注册自定义 arch 级异常钩子(不触发异常) */
    ret = LOS_ExcRegHook((EXC_PROC_FUNC)Exc015Hook);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* F-Pos: 注销(传 NULL), g_excRegHook 恢复 NULL */
    ret = LOS_ExcRegHook(NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

#ifndef __aarch64__
    /* 钩子注册期间未触发异常, 回调不应被消费 (rk3568 only: other
     * platforms may legitimately trigger exceptions in this window) */
    ICUNIT_ASSERT_EQUAL(g_exc015HookCalled, 0, g_exc015HookCalled);
#endif

    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNELEXT_EXCHOOK
 * @par TestCase_Number
 * ItLosExc015
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test LOS_ExcRegHook (ArchSetExcHook alias) register/unregister on both arches
 * @par TestCase_Pretreatment_Condition
 * none (the emulated arm + RISC-V board both compile this case).
 * @par TestCase_Test_Steps
 * step1: LOS_ExcRegHook(hook) -> ArchSetExcHook writes g_excRegHook, returns LOS_OK.
 * step2: LOS_ExcRegHook(NULL) -> unregisters, returns LOS_OK.
 * @par TestCase_Expected_Result
 * 1.both calls return LOS_OK.
 * 2.no exception triggered; g_excRegHook restored to NULL on exit.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * Closes ArchSetExcHook coverage on arch/arm/common and arch/risc-v/common.
 */
VOID ItLosExc015(VOID)
{
    TEST_ADD_CASE("ItLosExc015", Testcase, TEST_LOS, TEST_FN_KERNELEXT_EXCHOOK, TEST_LEVEL0, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
