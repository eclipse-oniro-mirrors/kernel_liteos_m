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
#include "It_los_mux.h"

static volatile UINT32 g_idleMuxRet302 = 0xFF;
static volatile UINT32 g_idleMuxDone302 = 0;
static UINT32 g_idleMuxId302 = 0xFFFFFFFF;

static VOID IdleHook302(VOID)
{
    if (g_idleMuxDone302 != 0) {
        return;
    }
    /* 空闲任务带 OS_TASK_FLAG_SYSTEM(los_task.c:607): 被系统任务校验拒绝, 不阻塞 */
    g_idleMuxRet302 = LOS_MuxPend(g_idleMuxId302, 1);
    g_idleMuxDone302 = 1;
}

/* 用例简要描述: 系统任务(空闲任务)上下文 LOS_MuxPend 被 LOS_ERRNO_MUX_PEND_IN_SYSTEM_TASK 拒绝且不占有互斥锁 */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;

    ret = LOS_MuxCreate(&g_idleMuxId302);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    g_idleMuxRet302 = 0xFF;
    g_idleMuxDone302 = 0;
    LOS_IdleHandlerHookReg(IdleHook302);

    /* 让出 CPU 使空闲任务获得调度, 有界等待钩子执行一次 */
    loop = 0;
    while ((g_idleMuxDone302 == 0) && (loop < 100)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }

    LOS_IdleHandlerHookReg(NULL);
    ICUNIT_GOTO_EQUAL(g_idleMuxDone302, 1, g_idleMuxDone302, EXIT);
    ICUNIT_GOTO_EQUAL(g_idleMuxRet302, LOS_ERRNO_MUX_PEND_IN_SYSTEM_TASK, g_idleMuxRet302, EXIT);

    /* 互斥锁仍空闲: 普通任务 Pend 立即成功, 证明其未被系统任务占有 */
    ret = LOS_MuxPend(g_idleMuxId302, LOS_WAIT_FOREVER);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxPost(g_idleMuxId302);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MuxDelete(g_idleMuxId302);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    g_idleMuxId302 = 0xFFFFFFFF;
    return LOS_OK;

EXIT:
    LOS_IdleHandlerHookReg(NULL);
    (VOID)LOS_MuxDelete(g_idleMuxId302);
    g_idleMuxId302 = 0xFFFFFFFF;
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_MUTEX
 * @par TestCase_Number
 * ItLosMux302
 * @par TestCase_TestCase_Type
 * Function test
 * @brief LOS_MuxPend called from the idle (system) task is rejected with LOS_ERRNO_MUX_PEND_IN_SYSTEM_TASK.
 * @par TestCase_Pretreatment_Condition
 * task context, mutex module enabled, idle hook slot free.
 * @par TestCase_Test_Steps
 * step1: create a mutex and register an idle hook that pends it with a non-zero timeout.
 * step2: yield the CPU (bounded) until the hook ran once, then unregister the hook.
 * step3: pend/post the mutex from the test task.
 * @par TestCase_Expected_Result
 * 1.The hook pend returns LOS_ERRNO_MUX_PEND_IN_SYSTEM_TASK and the mutex is still free.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * The idle task is a system task on every board (swtmr callbacks run in ISR on the emulated arm).
 */

VOID ItLosMux302(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosMux302", Testcase, TEST_LOS, TEST_FN_KERNEL_MUTEX, TEST_LEVEL1, TEST_FUNCTION);
}
