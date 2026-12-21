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

static volatile UINT32 g_extTask006State = 0;

static UINT32 ExtTask006Child(UINTPTR arg)
{
    (VOID)arg;
    g_extTask006State = 1U;

    (VOID)LOS_TaskDelay(BOX_EXT_LONG_DELAY);
    return 0U;
}

/* 用例简要描述: OsTaskDelete removes a task of the calling box; a second delete reports TSK_NOT_CREATED */

static UINT32 Task006Case(VOID)
{
    UINT32 child = 0;
    UINT32 status = 0;
    UINT32 ret;

    g_extTask006State = 0U;
    ret = BoxExtSpawn((TSK_ENTRY_FUNC)ExtTask006Child, "ext006", &child);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_GOTO_EQUAL(BoxExtWaitState(&g_extTask006State, 1U), TRUE, g_extTask006State, EXIT);
    ret = LOS_TaskStatusGet(child, &status);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsTaskDelete(child, 0U);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TaskStatusGet(child, &status);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_NOT_CREATED, ret, EXIT);
    ret = OsTaskDelete(child, 0U);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_NOT_CREATED, ret, EXIT);
    BoxExtReap();
    return LOS_OK;
EXIT:
    if (LOS_TaskStatusGet(child, &status) == LOS_OK) {
        (VOID)LOS_TaskDelete(child);
    }
    BoxExtReap();
    return LOS_NOK;
}

VOID ItLosBoxUsrTask006(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrTask006", Task006Case, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
