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
#include "syscalls.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

#ifdef LOSCFG_TASK_JOINABLE

#define JOIN_TEST_RETVAL 0x1234

extern VOID LOS_TaskStackRecycle(VOID);

static volatile UINT32 g_joinWorkerDone = 0;

static UINT32 JoinWorkerEntry(UINTPTR arg)
{
    (VOID)arg;
    LOS_TaskDelay(2);
    g_joinWorkerDone = 1;
    return JOIN_TEST_RETVAL;
}

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 taskID = 0;
    UINTPTR retval = 0;
    TSK_INIT_PARAM_S initParam = {0};

    ret = LOS_TaskJoin(0xFFFFFFF0, &retval);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    g_joinWorkerDone = 0;
    initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)JoinWorkerEntry;
#ifdef LOSCFG_PLATFORM_HI3322
    initParam.uwStackSize = 2048; /* FPU on, min-stack gate (see It_los_box_002.c) */
#else
    initParam.uwStackSize = 1024;
#endif
    initParam.pcName = "join_w";
    initParam.usTaskPrio = 5;
    initParam.uwResved = LOS_TASK_ATTR_JOINABLE;
    ret = LOS_TaskCreate(&taskID, &initParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_TaskJoin(taskID, &retval);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_joinWorkerDone, 1, g_joinWorkerDone, EXIT);

    ret = LOS_TaskJoin(taskID, &retval);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    LOS_TaskStackRecycle();

    return LOS_OK;
EXIT:
    return LOS_OK;
}

#else

static UINT32 TestCase(VOID)
{
    return LOS_OK;
}

#endif

VOID ItLosBoxUsrTask003(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrTask003", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
