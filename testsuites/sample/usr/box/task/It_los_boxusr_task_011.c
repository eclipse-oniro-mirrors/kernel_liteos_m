/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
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

/* 用例简要描述: LOS_TaskCreateStatic 参数校验五分支（NULL entry/NULL name/越界 prio/过小栈/越界 entry）+ DELAYED 态删除回收 + 垃圾 taskId 拒绝 */

#include "osTest.h"
#include "syscalls.h"
#include "../It_los_boxA_usr.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

static volatile UINT32 g_tsk006ChildHit = 0;

static VOID Tsk006Child(VOID)
{
    g_tsk006ChildHit = 1;
    /* park: the parent deletes this task while it is DELAYED */
    (VOID)LOS_TaskDelay(0x10000U);
    /* unreachable unless the delete failed to stop us */
    g_tsk006ChildHit = 2;
}

static UINT32 TestCase(VOID)
{
    UINT32 taskID = 0xFFFFFFFFU;
    UINT32 ret;
    TSK_INIT_PARAM_S param = {0};

    /* ---- param-check branches (OsUsrTaskCreateParamCheck) ---- */

    /* NULL entry -> LOS_ERRNO_TSK_PTR_NULL */
    param.pfnTaskEntry = NULL;
    param.pcName = "tsk006a";
    param.usTaskPrio = 5;
    param.uwStackSize = sizeof(g_boxUsrStaticStack);
    ret = LOS_TaskCreateStatic(&taskID, &param, (VOID *)g_boxUsrStaticStack);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_PTR_NULL, ret);

    /* NULL pcName -> same branch */
    param.pfnTaskEntry = (TSK_ENTRY_FUNC)Tsk006Child;
    param.pcName = NULL;
    ret = LOS_TaskCreateStatic(&taskID, &param, (VOID *)g_boxUsrStaticStack);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_PTR_NULL, ret);

    /* priority above OS_TASK_PRIORITY_LOWEST -> LOS_ERRNO_TSK_PRIOR_ERROR */
    param.pcName = "tsk006b";
    param.usTaskPrio = OS_TASK_PRIORITY_LOWEST + 1;
    ret = LOS_TaskCreateStatic(&taskID, &param, (VOID *)g_boxUsrStaticStack);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_PRIOR_ERROR, ret);

    /* uwStackSize below the minimum -> LOS_ERRNO_TSK_STKSZ_TOO_SMALL */
    param.usTaskPrio = 5;
    param.uwStackSize = 32;
    ret = LOS_TaskCreateStatic(&taskID, &param, (VOID *)g_boxUsrStaticStack);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_STKSZ_TOO_SMALL, ret);

    /* entry outside every usr text window -> layout range rejection */
    param.uwStackSize = sizeof(g_boxUsrStaticStack);
    param.pfnTaskEntry = (TSK_ENTRY_FUNC)0x20000000U;
    ret = LOS_TaskCreateStatic(&taskID, &param, (VOID *)g_boxUsrStaticStack);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- the delete reaping path (OsTaskDestroy + free-node calls) ---- */

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)Tsk006Child;
    param.uwStackSize = 2048; /* FPU on: min-stack gate (see It_los_boxusr_task_002.c) */
    param.pcName = "tsk006del";
    param.usTaskPrio = 5;
    ret = LOS_TaskCreate(&taskID, &param);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* let the child start and reach its parking delay */
    (VOID)LOS_TaskDelay(4);
    ICUNIT_GOTO_EQUAL(g_tsk006ChildHit, 1, g_tsk006ChildHit, EXIT);

    /* delete the DELAYED child: first exercise of the box usr delete path */
    ret = LOS_TaskDelete(taskID);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* the reaped id is gone: second delete must fail */
    ret = LOS_TaskDelete(taskID);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* garbage id: OsBoxTaskIdCheckInvalid branch */
    ret = LOS_TaskDelete(0x7ABCDEF1U);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    LOS_TaskStackRecycle();
    return LOS_OK;
EXIT:
    LOS_TaskStackRecycle();
    return LOS_OK;
}

VOID ItLosBoxUsrTask011(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrTask011", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
