/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "It_los_boxA_usr_ext_util.h"
#include "boxes_conf.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

/* 用例简要描述: OsUsrTaskCreateOnly 校验入口地址窗口与优先级上界后才会创建任务 */

static UINT32 ExtTask009Child(UINTPTR arg)
{
    (VOID)arg;
    return 0U;
}

#define EXT_TASK009_KERNEL_FLASH ((TSK_ENTRY_FUNC)0x08000000UL)

static UINT32 Task009Case(VOID)
{
    TSK_INIT_PARAM_S initParam = {0};
    UINTPTR pool = g_boxLocalPool[0];
    UINT32 child = 0;
    UINT32 ret;
    VOID *stack;

    stack = LOS_MemAllocAlign((VOID *)pool, BOX_EXT_TASK_STACK_SIZE, BOX_EXT_STACK_ALIGN);
    ICUNIT_ASSERT_NOT_EQUAL((UINTPTR)stack, (UINTPTR)NULL, (UINTPTR)stack);

    initParam.uwStackSize = BOX_EXT_TASK_STACK_SIZE;
    initParam.pcName = "ext009";
    initParam.usTaskPrio = BOX_EXT_CHILD_PRIO;
    initParam.uwResved = LOS_TASK_STATUS_DETACHED;

    initParam.pfnTaskEntry = EXT_TASK009_KERNEL_FLASH;
    ret = OsTaskCreateOnlyDynamic(&child, &initParam, stack);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_ID_INVALID, ret, EXIT);

    initParam.pfnTaskEntry = NULL;
    ret = OsTaskCreateOnlyDynamic(&child, &initParam, stack);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_PTR_NULL, ret, EXIT);

    initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)ExtTask009Child;
    initParam.usTaskPrio = OS_TASK_PRIORITY_LOWEST + 1U;
    ret = OsTaskCreateOnlyDynamic(&child, &initParam, stack);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_PRIOR_ERROR, ret, EXIT);

EXIT:
    (VOID)LOS_MemFree((VOID *)pool, stack);
    return LOS_OK;
}

VOID ItLosBoxUsrTask009(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrTask009", Task009Case, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
