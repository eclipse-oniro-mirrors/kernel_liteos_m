/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and in binary forms, with or without modification,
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
#include "los_ld_elflib.h"
#include "It_los_dynload.h"
#include "asm/memmap_config.h"

extern const CHAR __dynld_static_so;
extern const CHAR __dynld_static_so_end;

#define DYNLOAD_TEST_TASK_PRIO   25
#define DYNLOAD_TEST_TASK_STACK  0x600
#define DYNLOAD_TEST_ROUNDS      8

static volatile UINT32 g_dlRounds;
static volatile UINT32 g_testFailed;

/* 用例简要描述: 双任务并发下 STATIC 模块多次调度后仍可访问（memprot 跨任务稳定性） */
static VOID DynloadWorkerTask(UINT32 arg)
{
    (VOID)arg;
    INT32 (*pFunAdd)(INT32, INT32) = (INT32 (*)(INT32, INT32))LOS_FindSymByName(
        (VOID *)g_testDlHandle, "static_add");

    while (g_dlRounds < DYNLOAD_TEST_ROUNDS) {
        if (pFunAdd == NULL) {
            g_testFailed = 1;
            break;
        }
        if (pFunAdd((INT32)g_dlRounds, 2) != (INT32)g_dlRounds + 2) { // 2:Input Parameter
            g_testFailed = 1;
            break;
        }
        g_dlRounds++;
        LOS_TaskDelay(1); /* yield: force a cross-task schedule every round */
    }
}

STATIC UINT32 TestCase(VOID)
{
    UINT32 ret, len, i;
    VOID *testHandle = NULL;
    TSK_INIT_PARAM_S taskParam = {0};
    UINT32 workerTaskId = 0;
    INT32 (*pFunMulti)(INT32, INT32) = NULL;
    LD_MEM_CFG_S cfg = {0};
    CHAR name[LOS_TASK_NAMELEN] = {0};

    len = (UINT32)(&__dynld_static_so_end - &__dynld_static_so);

    cfg.regionNum = 1;
    cfg.regionList[0].type = LD_MEM_TYPE_ALL;
    cfg.regionList[0].address = DYNLOAD_KERNEL_DATA_START;
    cfg.regionList[0].size = DYNLOAD_KERNEL_DATA_SIZE;
    ret = LOS_ModuleSizeGet(&__dynld_static_so, len, &cfg);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    testHandle = LOS_MemLoadStatic("dynld_static.so", strlen("dynld_static.so"),
                                   &__dynld_static_so, len, &cfg);
    ICUNIT_ASSERT_NOT_EQUAL(testHandle, NULL, testHandle);

    /* The worker looks the module up through the shared global. */
    g_testDlHandle = (UINT32)(UINTPTR)testHandle;
    g_dlRounds = 0;
    g_testFailed = 0;

    (VOID)snprintf_s(name, sizeof(name), sizeof(name) - 1, "DynldWorker020");
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)DynloadWorkerTask;
    taskParam.uwStackSize = DYNLOAD_TEST_TASK_STACK;
    taskParam.usTaskPrio = DYNLOAD_TEST_TASK_PRIO;
    taskParam.pcName = name;
    ret = LOS_TaskCreate(&workerTaskId, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* The main task interleaves with the worker: each round the scheduler
     * swaps the two tasks; the module MPU state must survive every swap. */
    for (i = 0; i < DYNLOAD_TEST_ROUNDS * 2; i++) { // 2: main also loops while worker runs
        pFunMulti = (INT32 (*)(INT32, INT32))LOS_FindSymByName(testHandle, "static_multi");
        if (pFunMulti == NULL) {
            g_testFailed = 1;
            break;
        }
        if (pFunMulti(3, (INT32)(i + 1)) != 3 * (INT32)(i + 1)) { // 3:Input Parameter
            g_testFailed = 1;
            break;
        }
        LOS_TaskDelay(1);
    }

    while (g_dlRounds < DYNLOAD_TEST_ROUNDS) {
        LOS_TaskDelay(1);
    }
    (VOID)LOS_TaskDelete(workerTaskId);
    ICUNIT_GOTO_EQUAL(g_testFailed, 0, g_testFailed, EXIT);

EXIT:
    ret = LOS_ModuleUnload(testHandle);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosDynload020(VOID)
{
    TEST_ADD_CASE("ItLosDynload020", TestCase, TEST_LOS, TEST_DYNLOAD, TEST_LEVEL1, TEST_FUNCTION);
}
