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
extern UINT32 LOS_EventCondWrite(PEVENT_CB_S eventCB);

static volatile UINT32 g_condRet047 = 0xFFFFFFFF;

static VOID TaskF047(VOID)
{
    UINT32 ret;
    UINT32 timeout = 3; /* 3 ticks: 无人写事件, 必然超时 */

    g_testCount = 1;
    ret = EventCondRead(&g_pevent, &timeout);
    g_condRet047 = ret;
    g_testCount = 2;

    ret = LOS_TaskDelete(g_testTaskID01);
    ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_OK, ret);
    return;
}

/* 用例简要描述: EventCondRead 等待期内无人写事件, 超时后返回 LOS_ERRNO_EVENT_READ_TIMEOUT */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;
    TSK_INIT_PARAM_S task1;

    (void)memset_s(&task1, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    task1.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskF047;
    task1.pcName = "EventCondT047";
    task1.uwStackSize = TASK_STACK_SIZE_TEST;
    task1.usTaskPrio = TASK_PRIO_TEST - 2; // 2, set new task priority, it is higher than the test task.
    task1.uwResved = LOS_TASK_STATUS_DETACHED;

#ifdef LOSCFG_KERNEL_SMP
    task1.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif

    g_testCount = 0;
    g_condRet047 = 0xFFFFFFFF;
    g_pevent.uwEventID = 0;
    (void)LOS_EventInit(&g_pevent);

    ret = LOS_TaskCreate(&g_testTaskID01, &task1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 高优任务先于主任务运行: 已进入条件读阻塞(计数==1) */
    ICUNIT_GOTO_EQUAL(g_testCount, 1, g_testCount, EXIT);

    /* 有界等待超时到期(3 tick), 期间不写事件 */
    loop = 0;
    while ((g_testCount < 2) && (loop < 100)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_testCount, 2, g_testCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_condRet047, LOS_ERRNO_EVENT_READ_TIMEOUT, g_condRet047, EXIT);

    ret = LOS_EventDestroy(&g_pevent);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    return LOS_OK;

EXIT:
    (VOID)LOS_EventCondWrite(&g_pevent);
    (VOID)LOS_TaskDelete(g_testTaskID01);
    (VOID)LOS_EventDestroy(&g_pevent);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_EVENT
 * @par TestCase_Number
 * ItLosEvent047
 * @par TestCase_TestCase_Type
 * Function test
 * @brief EventCondRead times out with LOS_ERRNO_EVENT_READ_TIMEOUT when nobody writes the event.
 * @par TestCase_Pretreatment_Condition
 * task context, event module enabled.
 * @par TestCase_Test_Steps
 * step1: a higher-priority task calls EventCondRead with a 3-tick budget and blocks.
 * step2: the test task waits (bounded) without writing the event.
 * @par TestCase_Expected_Result
 * 1.The reader returns LOS_ERRNO_EVENT_READ_TIMEOUT once its budget is exhausted.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * EventCondRead is extern'd in-file (header declaration gated by dead macro LOSCFG_COMPAT_POSIX).
 */

VOID ItLosEvent047(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosEvent047", Testcase, TEST_LOS, TEST_FN_KERNEL_EVENT, TEST_LEVEL0, TEST_FUNCTION);
}
