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
#include "It_los_sem.h"

static volatile UINT32 g_idleSemRet307 = 0xFF;
static volatile UINT32 g_idleSemDone307 = 0;
static UINT32 g_idleSemId307 = 0xFFFFFFFF;

static VOID IdleHook307(VOID)
{
    if (g_idleSemDone307 != 0) {
        return;
    }
    /* 空闲任务带 OS_TASK_FLAG_SYSTEM(los_task.c:607): 中断检查通过后被系统任务校验拒绝, 不阻塞 */
    g_idleSemRet307 = LOS_SemPend(g_idleSemId307, 1);
    g_idleSemDone307 = 1;
}

/* 用例简要描述: 系统任务(空闲任务)上下文 LOS_SemPend 被 LOS_ERRNO_SEM_PEND_IN_SYSTEM_TASK 拒绝且不取走信号量 */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;
    INT32 semCount = 0xFF;

    /* 计数 0: 普通任务 Pend 会阻塞, 用以证明拒绝确因系统任务校验 */
    ret = LOS_SemCreate(0, &g_idleSemId307);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    g_idleSemRet307 = 0xFF;
    g_idleSemDone307 = 0;
    LOS_IdleHandlerHookReg(IdleHook307);

    /* 让出 CPU 使空闲任务获得调度, 有界等待钩子执行一次 */
    loop = 0;
    while ((g_idleSemDone307 == 0) && (loop < 100)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }

    LOS_IdleHandlerHookReg(NULL);
    ICUNIT_GOTO_EQUAL(g_idleSemDone307, 1, g_idleSemDone307, EXIT);
    ICUNIT_GOTO_EQUAL(g_idleSemRet307, LOS_ERRNO_SEM_PEND_IN_SYSTEM_TASK, g_idleSemRet307, EXIT);

    /* 信号量计数保持 0, 未被系统任务取走 */
    ret = LOS_SemGetValue(g_idleSemId307, &semCount);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(semCount, 0, semCount, EXIT);

    ret = LOS_SemDelete(g_idleSemId307);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    g_idleSemId307 = 0xFFFFFFFF;
    return LOS_OK;

EXIT:
    LOS_IdleHandlerHookReg(NULL);
    (VOID)LOS_SemDelete(g_idleSemId307);
    g_idleSemId307 = 0xFFFFFFFF;
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_SEM
 * @par TestCase_Number
 * ItLosSem307
 * @par TestCase_TestCase_Type
 * Function test
 * @brief LOS_SemPend called from the idle (system) task is rejected with LOS_ERRNO_SEM_PEND_IN_SYSTEM_TASK.
 * @par TestCase_Pretreatment_Condition
 * task context, semaphore module enabled, idle hook slot free.
 * @par TestCase_Test_Steps
 * step1: create a semaphore with count 0 and register an idle hook that pends it with a non-zero timeout.
 * step2: yield the CPU (bounded) until the hook ran once, then unregister the hook.
 * @par TestCase_Expected_Result
 * 1.The pend returns LOS_ERRNO_SEM_PEND_IN_SYSTEM_TASK and the semaphore count stays 0.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * Unlike ItLosSem306 (swtmr callback runs in ISR on the emulated arm), the idle task is a system task on every board.
 */

VOID ItLosSem307(VOID)
{
    TEST_ADD_CASE("ItLosSem307", Testcase, TEST_LOS, TEST_FN_KERNEL_SEM, TEST_LEVEL1, TEST_FUNCTION);
}

