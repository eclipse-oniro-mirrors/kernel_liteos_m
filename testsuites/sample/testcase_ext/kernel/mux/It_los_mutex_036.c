/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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
#include "It_los_mux.h"

#ifdef LOSCFG_MUTEX_WAITMODE_PRIO


#define TEST_TASK_NUM 4
#define TASK_IDX_HIGH 0 // priority 10
#define TASK_IDX_LOW  1 // priority 28
#define TASK_IDX_MID  2 // priority 20
#define TASK_IDX_MID2 3 // priority 20

static UINT32 g_testMux036;
static UINT32 g_gateSem[TEST_TASK_NUM];
static volatile UINT32 g_wakeOrder[TEST_TASK_NUM];
static volatile UINT32 g_wakeIdx;

static VOID TaskFunc036(UINT32 taskIdx)
{
    (VOID)LOS_SemPend(g_gateSem[taskIdx], LOS_WAIT_FOREVER);
    (VOID)LOS_MuxPend(g_testMux036, LOS_WAIT_FOREVER);
    g_wakeOrder[g_wakeIdx++] = taskIdx;
    (VOID)LOS_MuxPost(g_testMux036);
}

static VOID TaskFuncHigh(VOID)
{
    TaskFunc036(TASK_IDX_HIGH);
}

static VOID TaskFuncLow(VOID)
{
    TaskFunc036(TASK_IDX_LOW);
}

static VOID TaskFuncMid(VOID)
{
    TaskFunc036(TASK_IDX_MID);
}

static VOID TaskFuncMid2(VOID)
{
    TaskFunc036(TASK_IDX_MID2);
}

/* Summary: MuxCreate/MuxPend/MuxPost/MuxDelete(&g_testMux036); expects OK, g_wakeIdx=TEST_TASK_NUM. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 loop;
    TSK_INIT_PARAM_S task = {0};
#ifdef LOSCFG_KERNEL_SMP
    task.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
    UINT32 taskId[TEST_TASK_NUM];

    g_wakeIdx = 0;
    for (i = 0; i < TEST_TASK_NUM; i++) {
        g_wakeOrder[i] = 0xffffffff;
    }

    ret = LOS_MuxCreate(&g_testMux036);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    for (i = 0; i < TEST_TASK_NUM; i++) {
        ret = LOS_SemCreate(0, &g_gateSem[i]);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    }

    ret = LOS_MuxPend(g_testMux036, LOS_WAIT_FOREVER);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    task.uwStackSize = TASK_STACK_SIZE_TEST;
    task.uwResved = LOS_TASK_STATUS_DETACHED;

    task.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskFuncHigh;
    task.usTaskPrio = 10; // 10, highest pender.
    task.pcName = "Tsk036High";
    ret = LOS_TaskCreate(&taskId[TASK_IDX_HIGH], &task);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    task.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskFuncLow;
    task.usTaskPrio = 28; // 28, lowest pender.
    task.pcName = "Tsk036Low";
    ret = LOS_TaskCreate(&taskId[TASK_IDX_LOW], &task);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    task.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskFuncMid;
    task.usTaskPrio = 20; // 20, middle pender.
    task.pcName = "Tsk036Mid";
    ret = LOS_TaskCreate(&taskId[TASK_IDX_MID], &task);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    task.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskFuncMid2;
    task.usTaskPrio = 20; // 20, equal to Mid pender.
    task.pcName = "Tsk036Mid2";
    ret = LOS_TaskCreate(&taskId[TASK_IDX_MID2], &task);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    (VOID)LOS_SemPost(g_gateSem[TASK_IDX_HIGH]);
    (VOID)LOS_TaskDelay(1);
    (VOID)LOS_SemPost(g_gateSem[TASK_IDX_LOW]);
    (VOID)LOS_TaskDelay(1);
    (VOID)LOS_SemPost(g_gateSem[TASK_IDX_MID]);
    (VOID)LOS_TaskDelay(1);
    (VOID)LOS_SemPost(g_gateSem[TASK_IDX_MID2]);
    (VOID)LOS_TaskDelay(1);

    ret = LOS_MuxPost(g_testMux036);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    for (loop = 0; loop < 200; loop++) { // 200, bounded poll ticks for 4 handoffs.
        if (g_wakeIdx == TEST_TASK_NUM) {
            break;
        }
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_wakeIdx, TEST_TASK_NUM, g_wakeIdx, EXIT);

    ICUNIT_GOTO_EQUAL(g_wakeOrder[0], TASK_IDX_HIGH, g_wakeOrder[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_wakeOrder[1], TASK_IDX_MID, g_wakeOrder[1], EXIT);
    ICUNIT_GOTO_EQUAL(g_wakeOrder[2], TASK_IDX_MID2, g_wakeOrder[2], EXIT);
    ICUNIT_GOTO_EQUAL(g_wakeOrder[3], TASK_IDX_LOW, g_wakeOrder[3], EXIT);

EXIT:
    for (i = 0; i < TEST_TASK_NUM; i++) {
        (VOID)LOS_SemDelete(g_gateSem[i]);
    }
    (VOID)LOS_MuxDelete(g_testMux036);
    return LOS_OK;
}

VOID ItLosMux036(void)
{
    TEST_ADD_CASE("ItLosMux036", Testcase, TEST_LOS, TEST_FN_KERNEL_MUTEX, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
