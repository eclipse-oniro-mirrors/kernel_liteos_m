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
#include "It_los_hpl.h"

static VOID TaskF21(VOID)
{
    UINT32 i;

    /* Single HP_LOG call site: the static info is analysed and recorded once. */
    for (i = 0; i < HPL_TEST_LOG_COUNT; i++) {
        HP_LOG(HPL_DEBUG, "uniq %u", i);
    }
    g_testCount = 1;
}

static UINT32 TestCase(VOID)
{
    /* 循环重入(2026-11-25): 调用点 STATIC fmtId/analysis 跨轮缓存
     * (los_hpl_c_preprocessor.c OsHplAssistant: 已赋值即跳过静态信息
     * 重注册)——首轮该调用点注册 1 条 fmt 条目, 后续轮 0 条; 下方 fmt
     * 增量断言按首轮=1/后续=0 期望, args 条目断言(每轮 50 条)不变。 */
    static UINT32 s_fmtFirstRun = 1;
    UINT32 ret;
    UINT32 wait = 0;
    UINT32 fmtBefore;
    UINT32 fmtNow;
    UINT32 argsBefore;
    UINT32 argsNow;
    TSK_INIT_PARAM_S taskParam = {0};
#ifdef LOSCFG_KERNEL_SMP
    taskParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif

    TestHplPrepare();
    fmtBefore = g_hplFmtEntryCnt;
    argsBefore = g_hplArgsEntryCnt;
    g_testCount = 0;

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskF21;
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.pcName = "HplUnq021";
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    ret = LOS_TaskCreate(&g_testTaskID01, &taskParam);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    while ((g_testCount != 1) && (wait < HPL_TEST_WAIT_LIMIT)) {
        LOS_TaskDelay(1);
        wait++;
    }
    ICUNIT_ASSERT_EQUAL(g_testCount, 1, g_testCount);
    LOS_TaskDelay(HPL_TEST_DRAIN_TICKS);

    /* Core HPL mechanism: N logs from one call site produce exactly one
     * format entry (static info) and N argument entries. Under the script
     * preprocessor the static info lives in the build-time metadata file
     * instead, so the stream carries no format entry at all. */
    fmtNow = g_hplFmtEntryCnt;
#ifdef LOSCFG_KERNEL_HPL_SCRIPT_PREPROCESSOR
    ICUNIT_ASSERT_EQUAL(fmtNow - fmtBefore, 0, fmtNow - fmtBefore);
#else
    ICUNIT_ASSERT_EQUAL(fmtNow - fmtBefore, s_fmtFirstRun, fmtNow - fmtBefore);
#endif
    s_fmtFirstRun = 0;
    argsNow = g_hplArgsEntryCnt;
    ICUNIT_ASSERT_EQUAL(argsNow - argsBefore, HPL_TEST_LOG_COUNT, argsNow - argsBefore);


    return LOS_OK;
}

VOID ItLosHpl021(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosHpl021", TestCase, TEST_LOS, TEST_FN_KERNELEXT_HPL, TEST_LEVEL0, TEST_FUNCTION);
}
