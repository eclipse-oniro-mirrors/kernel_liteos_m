/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor that of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "osTest.h"
#include "It_los_event.h"

/* EventCondRead 声明被死宏 LOSCFG_COMPAT_POSIX 门控, 按工程先例(It_los_event_044.c)在用例内
 * extern 声明; 说明详见 It_los_event_045.c。 */
extern UINT32 EventCondRead(PEVENT_CB_S eventCB, UINT32 *timeout);

static volatile UINT32 g_idleReadRet049 = 0xFFFFFFFF;
static volatile UINT32 g_idleCondRet049 = 0xFFFFFFFF;
static volatile UINT32 g_idleDone049 = 0;

static VOID IdleHook049(VOID)
{
    UINT32 timeout = 0; /* 零预算: EventCondRead 仅打印告警后立即返回, 空闲任务不阻塞 */

    if (g_idleDone049 != 0) {
        return;
    }
    /* 空闲任务带 OS_TASK_FLAG_SYSTEM(los_task.c:607) */
    g_idleReadRet049 = LOS_EventRead(&g_pevent, 0x1, LOS_WAITMODE_OR, 1);
    g_idleCondRet049 = EventCondRead(&g_pevent, &timeout);
    g_idleDone049 = 1;
}

/* 用例简要描述: 系统任务(空闲任务)上下文调用 LOS_EventRead 被拒绝, 调用 EventCondRead 仅告警并按零预算返回超时 */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;

    g_idleReadRet049 = 0xFFFFFFFF;
    g_idleCondRet049 = 0xFFFFFFFF;
    g_idleDone049 = 0;
    g_pevent.uwEventID = 0;
    ret = LOS_EventInit(&g_pevent);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    LOS_IdleHandlerHookReg(IdleHook049);

    /* 让出 CPU 使空闲任务获得调度, 有界等待钩子执行一次 */
    loop = 0;
    while ((g_idleDone049 == 0) && (loop < 100)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }

    LOS_IdleHandlerHookReg(NULL);
    ICUNIT_GOTO_EQUAL(g_idleDone049, 1, g_idleDone049, EXIT);
    /* 系统任务读事件: 前置校验拒绝 (los_event.c:122) */
    ICUNIT_GOTO_EQUAL(g_idleReadRet049, LOS_ERRNO_EVENT_READ_IN_SYSTEM_TASK, g_idleReadRet049, EXIT);
    /* 条件读在系统任务仅告警不拒绝, 随后按 *timeout == 0 返回超时 (los_event.c:335-340) */
    ICUNIT_GOTO_EQUAL(g_idleCondRet049, LOS_ERRNO_EVENT_READ_TIMEOUT, g_idleCondRet049, EXIT);

    ret = LOS_EventDestroy(&g_pevent);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    return LOS_OK;

EXIT:
    LOS_IdleHandlerHookReg(NULL);
    (VOID)LOS_EventDestroy(&g_pevent);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_EVENT
 * @par TestCase_Number
 * ItLosEvent049
 * @par TestCase_TestCase_Type
 * Function test
 * @brief LOS_EventRead / EventCondRead called from the idle (system) task.
 * @par TestCase_Pretreatment_Condition
 * task context, event module enabled, idle hook slot free.
 * @par TestCase_Test_Steps
 * step1: register an idle hook that calls LOS_EventRead and EventCondRead(zero timeout).
 * step2: yield the CPU (bounded) until the hook ran once, then unregister the hook.
 * @par TestCase_Expected_Result
 * 1.LOS_EventRead returns LOS_ERRNO_EVENT_READ_IN_SYSTEM_TASK.
 * 2.EventCondRead only warns in a system task and returns LOS_ERRNO_EVENT_READ_TIMEOUT for a zero budget.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * EventCondRead is extern'd in-file (header declaration gated by dead macro LOSCFG_COMPAT_POSIX).
 */

VOID ItLosEvent049(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosEvent049", Testcase, TEST_LOS, TEST_FN_KERNEL_EVENT, TEST_LEVEL1, TEST_FUNCTION);
}
