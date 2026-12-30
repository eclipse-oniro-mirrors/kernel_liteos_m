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
#include "los_arch_context.h"

#if defined(LOS_ARCH_FPU_LAZY_STACK)

#define FP_TASK_NUM     4
#define FP_ITERATIONS   8
#define FP_ACC_STEPS    8

static UINT32 g_fpTaskID[FP_TASK_NUM];
static volatile UINT32 g_fpDoneCount;
static UINT32 g_fpRegFail[FP_TASK_NUM];
static UINT32 g_fpAccFail[FP_TASK_NUM];
static CHAR *g_fpNames[FP_TASK_NUM] = { "TskFp0", "TskFp1", "TskFp2", "TskFp3" };

static UINT32 g_fpPattern[FP_TASK_NUM][16];
static UINT32 g_fpReadback[FP_TASK_NUM][16];
/* Index of the FP task that ran last, and per-task count of probes that ran without a real switch. */
static volatile UINT32 g_fpLastRunner;
static UINT32 g_fpNoSwitch[FP_TASK_NUM];

/* Load S16-S31, yield to sibling tasks, then read back and compare. */
static VOID FpProbeRegs(UINT32 taskIdx, UINT32 *fail)
{
    UINT32 i;
    UINT32 *pattern = g_fpPattern[taskIdx];
    UINT32 *readback = g_fpReadback[taskIdx];
    UINT32 word;

    for (i = 0; i < 16; i++) {
        pattern[i] = ((taskIdx + 1) << 24) | 0x00AA0000u | i;
    }
    g_fpLastRunner = taskIdx;

    __asm__ volatile (
        "vldmia  %0, {s16-s31}\n\t"
        "bl      LOS_TaskYield\n\t"
        "vstmia  %1, {s16-s31}\n\t"
        :
        : "r"(pattern), "r"(readback)
        : "r0", "r1", "r2", "r3", "r12", "lr", "cc", "memory");

    if (g_fpLastRunner == taskIdx) {
        g_fpNoSwitch[taskIdx]++;
    }
    for (word = 0; word < 16; word++) {
        if (readback[word] != pattern[word]) {
            *fail = 1;
            break;
        }
    }
}

static VOID FpAccumulate(UINT32 taskIdx, UINT32 *fail)
{
    volatile float seed /* prevents constant folding */ = (float)(taskIdx + 1);
    float acc = 0.0f;
    float expect;
    UINT32 step;

    for (step = 0; step < FP_ACC_STEPS; step++) {
        acc += seed * 0.25f;
        g_fpLastRunner = taskIdx;
        (VOID)LOS_TaskYield();
    }
    expect = seed * 0.25f * (float)FP_ACC_STEPS;
    if (acc != expect) {
        *fail = 1;
    }
}

static VOID TaskF01(UINT32 taskIdx)
{
    UINT32 iter;

    for (iter = 0; iter < FP_ITERATIONS; iter++) {
        FpProbeRegs(taskIdx, &g_fpRegFail[taskIdx]);
    }
    FpAccumulate(taskIdx, &g_fpAccFail[taskIdx]);

    g_fpDoneCount++;
}

/* Summary: TaskLock/TASK_PARAM_INIT_ARG/TaskCreate/TaskUnlock; expects OK, g_fpRegFail[i]=0. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 loops = 0;
    TSK_INIT_PARAM_S task = { 0 };

    (VOID)memset_s(g_fpRegFail, sizeof(g_fpRegFail), 0, sizeof(g_fpRegFail));
    (VOID)memset_s(g_fpAccFail, sizeof(g_fpAccFail), 0, sizeof(g_fpAccFail));
    (VOID)memset_s(g_fpNoSwitch, sizeof(g_fpNoSwitch), 0, sizeof(g_fpNoSwitch));
    g_fpDoneCount = 0;
    g_fpLastRunner = FP_TASK_NUM;

    /* Create all FP tasks before any of them runs, so yield switches between them. */
    LOS_TaskLock();
    for (i = 0; i < FP_TASK_NUM; i++) {
#ifdef LOSCFG_KERNEL_SMP
        task.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
        task.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskF01;
        task.uwStackSize = TASK_STACK_SIZE_TEST;
        task.pcName = g_fpNames[i];
        task.usTaskPrio = TASK_PRIO_TEST - 1;
        task.uwResved = LOS_TASK_STATUS_DETACHED;
        LOS_TASK_PARAM_INIT_ARG(task, i);

        ret = LOS_TaskCreate(&g_fpTaskID[i], &task);
        if (ret != LOS_OK) {
            break;
        }
    }
    LOS_TaskUnlock();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    while ((g_fpDoneCount != FP_TASK_NUM) && (loops < 100)) { /* 100: wait loops cap */
        (VOID)LOS_TaskDelay(1);
        loops++;
    }

    for (i = 0; i < FP_TASK_NUM; i++) {
        ICUNIT_GOTO_EQUAL(g_fpRegFail[i], 0, g_fpRegFail[i], EXIT);
        ICUNIT_GOTO_EQUAL(g_fpAccFail[i], 0, g_fpAccFail[i], EXIT);
    }
    ICUNIT_GOTO_EQUAL(g_fpDoneCount, FP_TASK_NUM, g_fpDoneCount, EXIT);
    for (i = 0; i < FP_TASK_NUM; i++) {
        ICUNIT_GOTO_EQUAL(g_fpNoSwitch[i], 0, g_fpNoSwitch[i], EXIT);
    }

    return LOS_OK;

EXIT:
    for (i = 0; i < FP_TASK_NUM; i++) {
        (VOID)LOS_TaskDelete(g_fpTaskID[i]);
    }
    return LOS_OK;
}

VOID ItLosTask314(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosTask314", TestCase, TEST_LOS, TEST_FN_KERNEL_TASKMGMT, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOS_ARCH_FPU_LAZY_STACK */
