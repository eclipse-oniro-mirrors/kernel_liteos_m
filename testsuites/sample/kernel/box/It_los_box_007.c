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

#include "It_los_box.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

static volatile UINT32 g_scheduleFlag = 0;
static volatile UINT32 g_scheduleTaskID = 0;

static VOID ScheduleHiTaskEntry(VOID)
{
    g_scheduleFlag++;
    (VOID)LOS_TaskSuspend(LOS_CurTaskIDGet());
    g_scheduleFlag++;
    (VOID)LOS_TaskSuspend(LOS_CurTaskIDGet());
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 taskID = 0;
    UINT32 selfID;
    UINT32 selfPri;
    TSK_INIT_PARAM_S initParam = {0};

    selfID = LOS_CurTaskIDGet();
    LOS_Schedule();
    ICUNIT_ASSERT_EQUAL(LOS_CurTaskIDGet(), selfID, LOS_CurTaskIDGet());

    TSK_INFO_S taskInfo;
    ret = LOS_TaskInfoGet(selfID, &taskInfo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    selfPri = taskInfo.usTaskPrio;
    initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)ScheduleHiTaskEntry;
    initParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    initParam.pcName = "sched_hi";
    initParam.usTaskPrio = (selfPri > 0) ? (selfPri - 1) : selfPri;
    ret = LOS_TaskCreate(&taskID, &initParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    g_scheduleTaskID = taskID;

    ICUNIT_GOTO_EQUAL(g_scheduleFlag, 1, g_scheduleFlag, EXIT);

    LOS_Schedule();
    ICUNIT_GOTO_EQUAL(LOS_CurTaskIDGet(), selfID, LOS_CurTaskIDGet(), EXIT);
    ICUNIT_GOTO_EQUAL(g_scheduleFlag, 1, g_scheduleFlag, EXIT);

    ret = LOS_TaskResume(taskID);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_scheduleFlag, 2, g_scheduleFlag, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(g_scheduleTaskID);
    g_scheduleFlag = 0;
    g_scheduleTaskID = 0;
    return LOS_OK;
}

VOID ItLosBox007(VOID)
{
    TEST_ADD_CASE("ItLosBox007", Testcase, TEST_LOS, TEST_TASK, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
