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

/* los_event.h:338 的 EventCondRead 声明与其 LOS_EventCondRead 宏(L342-352)同被
 * #ifdef LOSCFG_COMPAT_POSIX 门控, 该宏在本树无任何 Kconfig/板级 config 定义源;
 * 函数本体不受门控、无条件编译。按工程先例(It_los_event_044.c 对 LOS_EventCondWrite
 * 的处理)在用例内 extern 声明; 上游修复声明门控后应移除本 extern。 */
extern UINT32 EventCondRead(PEVENT_CB_S eventCB, UINT32 *timeout);

static volatile UINT32 g_condIsrRet045 = 0xFFFFFFFF;
static volatile UINT32 g_condIsrDone045 = 0;
static UINT32 g_condIsrTimeout045 = 10;

static VOID HwiF045(VOID)
{
    TestHwiClear(HWI_NUM_TEST);

    g_condIsrRet045 = EventCondRead(&g_pevent, &g_condIsrTimeout045);
    g_condIsrDone045 = 1;
}

/* 用例简要描述: EventCondRead 参数与上下文校验:NULL 控制块/零超时/持任务锁/中断上下文 均被拒绝且不阻塞 */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;
    UINT32 timeout = 10;
    HWI_PRIOR_T hwiPrio = 3;
    HWI_MODE_T mode = 0;

    g_pevent.uwEventID = 0;
    ret = LOS_EventInit(&g_pevent);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* F-Inv: NULL 控制块 -> LOS_ERRNO_EVENT_PTR_NULL (los_event.c:327) */
    ret = EventCondRead(NULL, &timeout);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_EVENT_PTR_NULL, ret, EXIT);

    /* F-Inv: 超时预算为 0 -> LOS_ERRNO_EVENT_READ_TIMEOUT, 不进入等待 (los_event.c:339) */
    timeout = 0;
    ret = EventCondRead(&g_pevent, &timeout);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_EVENT_READ_TIMEOUT, ret, EXIT);

    /* F-Inv: 调用方持任务锁 -> 不可抢占, LOS_ERRNO_EVENT_READ_IN_LOCK, 超时预算不被改写 (los_event.c:346) */
    timeout = 10;
    LOS_TaskLock();
    ret = EventCondRead(&g_pevent, &timeout);
    LOS_TaskUnlock();
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_EVENT_READ_IN_LOCK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(timeout, 10, timeout, EXIT);

    /* F-Inv: 中断上下文 -> LOS_ERRNO_EVENT_READ_IN_INTERRUPT (los_event.c:331) */
    g_condIsrRet045 = 0xFFFFFFFF;
    g_condIsrDone045 = 0;
    g_condIsrTimeout045 = 10;
    ret = LOS_HwiCreate(HWI_NUM_TEST, hwiPrio, mode, (HWI_PROC_FUNC)HwiF045, NULL);
#ifdef LOSCFG_KERNEL_SMP
    (VOID)LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
#endif
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    TestHwiTrigger(HWI_NUM_TEST);
    loop = 0;
    while ((g_condIsrDone045 == 0) && (loop < 100)) { /* 中断已触发, 有界等待其执行完 */
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_condIsrDone045, 1, g_condIsrDone045, EXIT);
    ICUNIT_GOTO_EQUAL(g_condIsrRet045, LOS_ERRNO_EVENT_READ_IN_INTERRUPT, g_condIsrRet045, EXIT);
    ICUNIT_GOTO_EQUAL(g_condIsrTimeout045, 10, g_condIsrTimeout045, EXIT);

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    (VOID)LOS_EventDestroy(&g_pevent);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_EVENT
 * @par TestCase_Number
 * ItLosEvent045
 * @par TestCase_TestCase_Type
 * Function test
 * @brief EventCondRead parameter and context guards (NULL cb / zero timeout / task-locked / interrupt).
 * @par TestCase_Pretreatment_Condition
 * task context, event module enabled.
 * @par TestCase_Test_Steps
 * step1: EventCondRead(NULL, &timeout) expects LOS_ERRNO_EVENT_PTR_NULL.
 * step2: EventCondRead with *timeout == 0 expects LOS_ERRNO_EVENT_READ_TIMEOUT.
 * step3: EventCondRead under LOS_TaskLock expects LOS_ERRNO_EVENT_READ_IN_LOCK and untouched timeout.
 * step4: EventCondRead in a hardware interrupt expects LOS_ERRNO_EVENT_READ_IN_INTERRUPT.
 * @par TestCase_Expected_Result
 * 1.All four guards reject the call with their specific error codes and never block.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * EventCondRead is extern'd in-file: its header declaration is gated by dead macro LOSCFG_COMPAT_POSIX.
 */

VOID ItLosEvent045(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosEvent045", Testcase, TEST_LOS, TEST_FN_KERNEL_EVENT, TEST_LEVEL0, TEST_FUNCTION);
}
