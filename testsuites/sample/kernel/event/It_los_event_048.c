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

static volatile UINT32 g_condRet048 = 0xFFFFFFFF;
static volatile UINT32 g_condRemain048 = 0xFFFFFFFF;

static VOID TaskF048(VOID)
{
    UINT32 ret;
    UINT32 timeout = LOS_WAIT_FOREVER;

    g_testCount = 1;
    ret = EventCondRead(&g_pevent, &timeout);
    g_condRet048 = ret;
    g_condRemain048 = timeout;
    g_testCount = 2;

    ret = LOS_TaskDelete(g_testTaskID01);
    ICUNIT_ASSERT_EQUAL_VOID(ret, LOS_OK, ret);
    return;
}

/* 用例简要描述: EventCondRead 永久等待被 LOS_EventCondWrite 唤醒:返回 LOS_OK 且超时值保持 LOS_WAIT_FOREVER */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    TSK_INIT_PARAM_S task1;

    (void)memset_s(&task1, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    task1.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskF048;
    task1.pcName = "EventCondT048";
    task1.uwStackSize = TASK_STACK_SIZE_TEST;
    task1.usTaskPrio = TASK_PRIO_TEST - 2; // 2, set new task priority, it is higher than the test task.
    task1.uwResved = LOS_TASK_STATUS_DETACHED;

#ifdef LOSCFG_KERNEL_SMP
    task1.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif

    g_testCount = 0;
    g_condRet048 = 0xFFFFFFFF;
    g_condRemain048 = 0xFFFFFFFF;
    g_pevent.uwEventID = 0;
    (void)LOS_EventInit(&g_pevent);

    ret = LOS_TaskCreate(&g_testTaskID01, &task1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ICUNIT_GOTO_EQUAL(g_testCount, 1, g_testCount, EXIT);

    ret = LOS_EventCondWrite(&g_pevent);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ICUNIT_GOTO_EQUAL(g_testCount, 2, g_testCount, EXIT);
    ICUNIT_GOTO_EQUAL(g_condRet048, LOS_OK, g_condRet048, EXIT);
    /* 永久等待不走耗时扣减, 超时值原样保持 */
    ICUNIT_GOTO_EQUAL(g_condRemain048, LOS_WAIT_FOREVER, g_condRemain048, EXIT);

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
 * ItLosEvent048
 * @par TestCase_TestCase_Type
 * Function test
 * @brief EventCondRead with LOS_WAIT_FOREVER is woken by LOS_EventCondWrite and keeps the timeout value.
 * @par TestCase_Pretreatment_Condition
 * task context, event module enabled.
 * @par TestCase_Test_Steps
 * step1: a higher-priority task calls EventCondRead with LOS_WAIT_FOREVER and blocks.
 * step2: the test task calls LOS_EventCondWrite to wake it.
 * @par TestCase_Expected_Result
 * 1.The woken reader gets LOS_OK and its timeout stays LOS_WAIT_FOREVER (no elapsed-time subtraction).
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * EventCondRead is extern'd in-file (header declaration gated by dead macro LOSCFG_COMPAT_POSIX).
 */

VOID ItLosEvent048(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosEvent048", Testcase, TEST_LOS, TEST_FN_KERNEL_EVENT, TEST_LEVEL0, TEST_FUNCTION);
}
