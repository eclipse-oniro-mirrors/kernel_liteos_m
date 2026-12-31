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
#include "It_los_task.h"

static VOID TaskF309(UINT32 arg)
{
    (VOID)arg;
}

/* Summary: TaskCreate/TaskStatusGet/TaskDelay/TaskDelete(&taskID); expects OK/OS_TASK_STATUS_ZOMBIE/TSK_IS_ZOMBIE. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 taskID = 0xFFFFFFFF;
    UINT32 status = 0;
    UINT32 loop;
    UINTPTR retval = 0;
    TSK_INIT_PARAM_S taskParam = {0};
#ifdef LOSCFG_KERNEL_SMP
    taskParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskF309;
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.pcName = "Tsk309Z";
    taskParam.usTaskPrio = TASK_PRIO_TEST - 2;
    taskParam.uwResved = LOS_TASK_ATTR_JOINABLE;

    ret = LOS_TaskCreate(&taskID, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    loop = 0;
    do {
        ret = LOS_TaskStatusGet(taskID, &status);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        if (status & OS_TASK_STATUS_ZOMBIE) {
            break;
        }
        loop++;
        (VOID)LOS_TaskDelay(1);
    } while (loop < 1000);
    ICUNIT_GOTO_EQUAL((status & OS_TASK_STATUS_ZOMBIE), OS_TASK_STATUS_ZOMBIE, status, EXIT);

    ret = LOS_TaskDelete(taskID);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_IS_ZOMBIE, ret, EXIT);

    ret = LOS_TaskResume(taskID);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_IS_ZOMBIE, ret, EXIT);

    ret = LOS_TaskPriSet(taskID, TASK_PRIO_TEST - 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_IS_ZOMBIE, ret, EXIT);

    ret = LOS_TaskJoin(taskID, &retval);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    return LOS_OK;

EXIT:
    if (taskID != 0xFFFFFFFF) {
        (VOID)LOS_TaskJoin(taskID, &retval);
    }
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_TASKMGMT
 * @par TestCase_Number
 * ItLosTask309
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test negative operations on a zombie task
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: create a joinable task which exits immediately and becomes zombie.
 * step2: LOS_TaskDelete/LOS_TaskResume/LOS_TaskPriSet on it, expect LOS_ERRNO_TSK_IS_ZOMBIE.
 * step3: LOS_TaskJoin reaps the zombie, expect LOS_OK.
 * @par TestCase_Expected_Result
 * 1.All zombie-state rejections return LOS_ERRNO_TSK_IS_ZOMBIE; Join returns LOS_OK.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosTask309(VOID)
{
    TEST_ADD_CASE("ItLosTask309", TestCase, TEST_LOS, TEST_FN_KERNEL_TASKMGMT, TEST_LEVEL1, TEST_FUNCTION);
}
