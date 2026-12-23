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

/* 用例简要描述: LOS_TaskUsrExit 显式退出契约：joinable 子任务中途显式退出（ret 规格忽略）、LOS_TaskJoin 阻塞唤醒、退出点哨兵、二次 join 拒绝 */

#include "osTest.h"
#include "syscalls.h"
#include "../It_los_boxA_usr.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

#ifdef LOSCFG_TASK_JOINABLE

static volatile UINT32 g_usrExitDone = 0;

static VOID UsrExitChild(VOID)
{
    g_usrExitDone = 1;
    /* explicit mid-task exit; the spec pins the ret argument as ignored */
    (VOID)LOS_TaskUsrExit(0x5AU);
    /* unreachable sentinel: an exit that returned would bump this to 2 */
    g_usrExitDone = 2;
}

static UINT32 TestCase(VOID)
{
    UINT32 taskID = 0;
    UINT32 ret;
    UINTPTR retval = 0;
    TSK_INIT_PARAM_S param = {0};

    g_usrExitDone = 0;
    param.pfnTaskEntry = (TSK_ENTRY_FUNC)UsrExitChild;
    param.uwStackSize = sizeof(g_boxUsrStaticStack);
    param.pcName = "Usr005Exit";
    param.usTaskPrio = 5;
    param.uwResved = LOS_TASK_ATTR_JOINABLE;
    ret = LOS_TaskCreateStatic(&taskID, &param, (VOID *)g_boxUsrStaticStack);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* blocks until the explicit exit flips the child to zombie */
    ret = LOS_TaskJoin(taskID, &retval);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* done must sit at the pre-exit value, not the sentinel (2) */
    ICUNIT_GOTO_EQUAL(g_usrExitDone, 1, g_usrExitDone, EXIT);

    /* the reaped task cannot be joined again */
    ret = LOS_TaskJoin(taskID, &retval);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    LOS_TaskStackRecycle();
    return LOS_OK;
EXIT:
    LOS_TaskStackRecycle();
    return LOS_OK;
}

#else

static UINT32 TestCase(VOID)
{
    return LOS_OK;
}

#endif /* LOSCFG_TASK_JOINABLE */

VOID ItLosBoxUsrTask010(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrTask010", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
