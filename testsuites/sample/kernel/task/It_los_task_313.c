/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 * conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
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
#include "It_los_task.h"

#if defined(LOSCFG_OBSOLETE_API) && defined(LOSCFG_TASK_STACK_STATIC_ALLOCATION)

static CHAR g_stack313[OS_TSK_TEST_STACK_SIZE] __attribute__((aligned(16)));

static VOID *Task313(VOID *arg)
{
    (VOID)arg;
    g_testCount++;
    return NULL;
}

/* 用例简要描述: 老方式 stackAddr：挂起态创建 / 回落动态栈 / 复用内部校验 / 不影响 LOS_TaskCreateStatic */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 taskId = 0xFFFFFFFF; /* 0xFFFFFFFF: no task yet, rejected by the task id check */
    UINT32 usedCount;
    UINT32 inUserStack;
    UINT32 minStackSize;
    TSK_INIT_PARAM_S param = { 0 };
    TSK_INFO_S info = { 0 };
    VOID *taskStack = NULL;

    g_testCount = 0;
#ifdef LOSCFG_KERNEL_SMP
    param.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
    param.pfnTaskEntry = (TSK_ENTRY_FUNC)Task313;
    param.uwStackSize = 0x1000;
    param.pcName = "Tsk313";
    param.usTaskPrio = TASK_PRIO_TEST - 1;
    taskStack = LOS_MemAllocAlign(OS_TASK_STACK_ADDR, param.uwStackSize, LOSCFG_STACK_POINT_ALIGN_SIZE);
    ICUNIT_ASSERT_NOT_EQUAL((UINTPTR)taskStack, 0, (UINTPTR)taskStack);
    param.stackAddr = (UINTPTR)taskStack;

    /* F-Pos: LOS_TaskCreateOnly + stackAddr leaves the task suspended, address and size are taken as is */
    ret = LOS_TaskCreateOnly(&taskId, &param);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_testCount, 0, g_testCount, EXIT);
    ret = LOS_TaskInfoGet(taskId, &info);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(info.uwTopOfStack, (UINTPTR)taskStack, (UINT32)(UINTPTR)info.uwTopOfStack, EXIT);
    ICUNIT_GOTO_EQUAL(info.uwStackSize, 0x1000, info.uwStackSize, EXIT);
    ret = LOS_TaskResume(taskId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_testCount, 1, g_testCount, EXIT);

    /* F-Pos: stackAddr == 0 falls back to a dynamically allocated stack */
    param.stackAddr = 0;
    ret = LOS_TaskCreateOnly(&taskId, &param);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)memset_s(&info, sizeof(TSK_INFO_S), 0, sizeof(TSK_INFO_S));
    ret = LOS_TaskInfoGet(taskId, &info);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    inUserStack = (info.uwTopOfStack >= (UINTPTR)taskStack) &&
        (info.uwTopOfStack < ((UINTPTR)taskStack + 0x1000));
    ICUNIT_GOTO_EQUAL(inUserStack, 0, (UINT32)(UINTPTR)info.uwTopOfStack, EXIT);
    ret = LOS_TaskDelete(taskId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: stackAddr goes through the same checks as LOS_TaskCreateOnlyStatic; failures take no TCB */
    usedCount = TaskUsedCountGet();
    param.stackAddr = (UINTPTR)taskStack;
    param.uwStackSize = 0x1003; /* 0x1003: The size is not aligned */
    ret = LOS_TaskCreate(&taskId, &param);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_STKSZ_NOT_ALIGN, ret, EXIT);
    param.uwStackSize = 0x1000;
    param.stackAddr = (UINTPTR)taskStack + 4;
    ret = LOS_TaskCreate(&taskId, &param);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_STKSZ_NOT_ALIGN, ret, EXIT);
    param.stackAddr = (UINTPTR)taskStack;
    param.uwStackSize = 0;
    ret = LOS_TaskCreate(&taskId, &param);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_STKSZ_TOO_SMALL, ret, EXIT);
    minStackSize = TRUNCATE(KERNEL_TSK_MIN_STACK_SIZE, LOSCFG_STACK_POINT_ALIGN_SIZE) -
        LOSCFG_STACK_POINT_ALIGN_SIZE;
    param.uwStackSize = minStackSize;
    ret = LOS_TaskCreate(&taskId, &param);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_STKSZ_TOO_SMALL, ret, EXIT);
    param.uwStackSize = 0x1000;
    ret = LOS_TaskCreateOnly(NULL, &param);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_ID_INVALID, ret, EXIT);
    param.pcName = NULL;
    ret = LOS_TaskCreate(&taskId, &param);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_TSK_NAME_EMPTY, ret, EXIT);
    param.pcName = "Tsk313";
    ICUNIT_GOTO_EQUAL(TaskUsedCountGet(), usedCount, TaskUsedCountGet(), EXIT);

    /* F-Pos: LOS_TaskCreateStatic uses topStack only, a non-zero stackAddr does not affect it */
    param.uwStackSize = sizeof(g_stack313);
    ret = LOS_TaskCreateOnlyStatic(&taskId, &param, g_stack313);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)memset_s(&info, sizeof(TSK_INFO_S), 0, sizeof(TSK_INFO_S));
    ret = LOS_TaskInfoGet(taskId, &info);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(info.uwTopOfStack, (UINTPTR)g_stack313, (UINT32)(UINTPTR)info.uwTopOfStack, EXIT);
    ret = LOS_TaskDelete(taskId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_MemFree(OS_TASK_STACK_ADDR, taskStack);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    return LOS_OK;

EXIT:
    (VOID)LOS_TaskDelete(taskId);
    (VOID)LOS_MemFree(OS_TASK_STACK_ADDR, taskStack);
    return LOS_OK;
}

VOID ItLosTask313(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosTask313", TestCase, TEST_LOS, TEST_FN_KERNEL_TASKMGMT, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
