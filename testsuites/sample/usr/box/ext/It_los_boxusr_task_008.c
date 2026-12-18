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

#include "It_los_boxA_usr_ext_util.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

static volatile UINT32 g_extTask008State = 0;

static UINT64 g_extTask008ForeignAnchor;
#define EXT_TASK008_FOREIGN_STACK ((VOID *)&g_extTask008ForeignAnchor)
static const UINT32 g_extTask008RoSlot = 0U;

static UINT32 ExtTask008Child(UINTPTR arg)
{
    (VOID)arg;
    g_extTask008State = 1U;
    return 0U;
}

/* 用例简要描述: OsTaskCreateOnlyDynamic validates its pointers and the stack pool before creating */

static UINT32 Task008Case(VOID)
{
    TSK_INIT_PARAM_S initParam = {0};
    UINT32 child = 0;
    UINT32 status = 0;
    VOID *stack = NULL;
    UINTPTR pool = g_boxLocalPool[0];
    UINT32 ret;
    BOOL created = FALSE;

    initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)ExtTask008Child;
    initParam.uwStackSize = BOX_EXT_TASK_STACK_SIZE;
    initParam.pcName = "ext008";
    initParam.usTaskPrio = BOX_EXT_CHILD_PRIO;
    initParam.uwResved = LOS_TASK_STATUS_DETACHED;

    ret = OsTaskCreateOnlyDynamic(NULL, &initParam, EXT_TASK008_FOREIGN_STACK);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_PTR_NULL, ret);
    ret = OsTaskCreateOnlyDynamic(&child, NULL, EXT_TASK008_FOREIGN_STACK);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_PTR_NULL, ret);
    ret = OsTaskCreateOnlyDynamic(&child, &initParam, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_PTR_NULL, ret);
    ret = OsTaskCreateOnlyDynamic((UINT32 *)(UINTPTR)&g_extTask008RoSlot, &initParam,
                                  EXT_TASK008_FOREIGN_STACK);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_PTR_NULL, ret);

    ret = OsTaskCreateOnlyDynamic(&child, &initParam, EXT_TASK008_FOREIGN_STACK);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_ID_INVALID, ret);

    stack = LOS_MemAllocAlign((VOID *)pool, BOX_EXT_TASK_STACK_SIZE, BOX_EXT_STACK_ALIGN);
    ICUNIT_ASSERT_NOT_EQUAL((UINTPTR)stack, (UINTPTR)NULL, (UINTPTR)stack);
    g_extTask008State = 0U;
    ret = OsTaskCreateOnlyDynamic(&child, &initParam, stack);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    created = TRUE;
    ICUNIT_GOTO_NOT_EQUAL(child, 0U, child, EXIT);

    LOS_TaskDelay(BOX_EXT_REAP_TICKS);
    ICUNIT_GOTO_EQUAL(g_extTask008State, 0U, g_extTask008State, EXIT);
    ret = LOS_TaskResume(child);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(BoxExtWaitState(&g_extTask008State, 1U), TRUE, g_extTask008State, EXIT);
    LOS_TaskDelay(BOX_EXT_REAP_TICKS);
    ret = LOS_TaskStatusGet(child, &status);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_NOT_CREATED, ret, EXIT);

    BoxExtReap();
    return LOS_OK;
EXIT:
    if (created) {
        if (LOS_TaskStatusGet(child, &status) == LOS_OK) {
            (VOID)LOS_TaskDelete(child);
        }

        BoxExtReap();
    } else {
        (VOID)LOS_MemFree((VOID *)pool, stack);
    }
    return LOS_NOK;
}

VOID ItLosBoxUsrTask008(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrTask008", Task008Case, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
