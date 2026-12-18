/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * los/task_dtfuzz.c -- LOS 任务族 10 目标（1:1 移植 sample/fuzz/los/task）。
 * 优先级/栈尺寸字节驱动；句柄类变异经 FuzzGuardTaskId 重定向保护；
 * 自建任务同 exec 无条件回收（joinable 兜底 join，ZOMBIE 教训）。
 * join/backtrace 等重操作降档预算。
 */

#include "dtfuzz.h"
#include "osTest.h"
#include "fuzz_common.h"
#include "los_task.h"
#include "los_backtrace.h"
#include <string.h>

static VOID FzTaskEntry(UINT32 arg)
{
    for (;;) { LOS_TaskDelay(10 + (arg & 0xF)); }
}

static VOID FzJoinEntry(UINT32 arg)
{
    LOS_TaskDelay(1 + (arg & 0x3));
    (VOID)LOS_TaskDelete(LOS_CurTaskIDGet());
}

static VOID FzParamInit(TSK_INIT_PARAM_S *p, CHAR *name, TSK_ENTRY_FUNC entry)
{
    (VOID)memset(p, 0, sizeof(*p));
#ifdef LOSCFG_KERNEL_SMP
    p->usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
    p->pcName = name;
    p->pfnTaskEntry = entry;
    p->uwStackSize = 0x400;
    p->usTaskPrio = 20;
}

/* ---- task_create: prio/stack 变异 ---- */
static int TaskCreateOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    UINT32 tid = 0;
    TSK_INIT_PARAM_S param;
    FzParamInit(&param, "FzT", (TSK_ENTRY_FUNC)FzTaskEntry);
    param.usTaskPrio = (UINT16)(DtfuzzRdU32(data, size, 0) % 32);
    param.uwStackSize = 0x400 + (DtfuzzRdU32(data, size, 4) & 0xF) * 128;
    if (LOS_TaskCreate(&tid, &param) == LOS_OK) {
        (VOID)LOS_TaskDelete(tid);
    }
    return 0;
}
static const UINT8 kTaskCreateSeed[] = { 0x14, 0, 0, 0, 0x00, 0, 0, 0 };
static const DtfuzzTarget kTaskCreate = {
    "task_create", TaskCreateOneInput, kTaskCreateSeed, sizeof(kTaskCreateSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskCreate, "ItDtfuzzLosTaskCreate", kTaskCreate, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

/* ---- task_createonly: prio 变异 ---- */
static int TaskCreateOnlyOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 tid = 0;
    TSK_INIT_PARAM_S param;
    FzParamInit(&param, "FzTC", (TSK_ENTRY_FUNC)FzTaskEntry);
    param.usTaskPrio = (UINT16)(DtfuzzRdU32(data, size, 0) % 32);
    if (LOS_TaskCreateOnly(&tid, &param) == LOS_OK) {
        (VOID)LOS_TaskDelete(tid);
    }
    return 0;
}
static const UINT8 kTaskCreateOnlySeed[] = { 0x14, 0, 0, 0 };
static const DtfuzzTarget kTaskCreateOnly = {
    "task_createonly", TaskCreateOnlyOneInput, kTaskCreateOnlySeed, sizeof(kTaskCreateOnlySeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskCreateOnly, "ItDtfuzzLosTaskCreateOnly", kTaskCreateOnly, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

/* ---- task_delete: 变异句柄经守卫 + 自建无条件兜底删 ---- */
static int TaskDeleteOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 tid = 0;
    TSK_INIT_PARAM_S param;
    FzParamInit(&param, "FzT", (TSK_ENTRY_FUNC)FzTaskEntry);
    if (LOS_TaskCreate(&tid, &param) != LOS_OK) { return 0; }
    UINT32 mId = FuzzGuardTaskId(DtfuzzRdU32(data, size, 0), tid);
    if (mId != tid) {
        (VOID)LOS_TaskDelete(mId); /* 越界/重定向：只打错误分支或删自建 */
    }
    (VOID)LOS_TaskDelete(tid);
    return 0;
}
static const UINT8 kTaskDeleteSeed[] = { 0x00, 0, 0, 0 };
static const DtfuzzTarget kTaskDelete = {
    "task_delete", TaskDeleteOneInput, kTaskDeleteSeed, sizeof(kTaskDeleteSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskDelete, "ItDtfuzzLosTaskDelete", kTaskDelete, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

/* ---- task_join: JOINABLE + 守卫变异 + 无条件兜底 join ---- */
static int TaskJoinOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 tid = 0;
    UINTPTR retval = 0;
    TSK_INIT_PARAM_S param;
    FzParamInit(&param, "FzTJ", (TSK_ENTRY_FUNC)FzJoinEntry);
    param.uwResved = LOS_TASK_ATTR_JOINABLE;
    if (LOS_TaskCreate(&tid, &param) != LOS_OK) { return 0; }
    UINT32 mId = FuzzGuardTaskId(DtfuzzRdU32(data, size, 0), tid);
    (VOID)LOS_TaskJoin(mId, &retval);
    (VOID)LOS_TaskJoin(tid, &retval); /* 兜底回收，防 ZOMBIE 累积 */
    return 0;
}
static const UINT8 kTaskJoinSeed[] = { 0x00, 0, 0, 0 };
static const DtfuzzTarget kTaskJoin = {
    "task_join", TaskJoinOneInput, kTaskJoinSeed, sizeof(kTaskJoinSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskJoin, "ItDtfuzzLosTaskJoin", kTaskJoin, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

/* ---- task_lock_unlock ---- */
static int TaskLockOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    LOS_TaskLock();
    LOS_TaskUnlock();
    return 0;
}
static const UINT8 kTaskLockSeed[] = { 0x00 };
static const DtfuzzTarget kTaskLock = {
    "task_lock_unlock", TaskLockOneInput, kTaskLockSeed, sizeof(kTaskLockSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskLockUnlock, "ItDtfuzzLosTaskLockUnlock", kTaskLock, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

/* ---- task_priget: 守卫变异 + 低频 info/status/name getter 段 ---- */
static int TaskPriGetOneInput(const uint8_t *data, size_t size)
{
    if (size < 5) { return 0; }
    UINT32 tid = 0;
    TSK_INIT_PARAM_S param;
    FzParamInit(&param, "FzT", (TSK_ENTRY_FUNC)FzTaskEntry);
    if (LOS_TaskCreate(&tid, &param) != LOS_OK) { return 0; }
    UINT32 mId = FuzzGuardTaskId(DtfuzzRdU32(data, size, 0), tid);
    (VOID)LOS_TaskPriGet(mId);
    if (data[4] & 1) {
        TSK_INFO_S info;
        UINT32 st = 0;
        (VOID)LOS_TaskInfoGet(tid, &info);
        (VOID)LOS_TaskStatusGet(tid, &st);
        (VOID)LOS_TaskNameGet(tid);
        (VOID)LOS_TaskIsScheduled();
    }
    (VOID)LOS_TaskDelete(tid);
    return 0;
}
static const UINT8 kTaskPriGetSeed[] = { 0x00, 0, 0, 0, 0x01 };
static const DtfuzzTarget kTaskPriGet = {
    "task_priget", TaskPriGetOneInput, kTaskPriGetSeed, sizeof(kTaskPriGetSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskPriGet, "ItDtfuzzLosTaskPriGet", kTaskPriGet, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

/* ---- task_priset: 守卫变异句柄 + prio 变异 ---- */
static int TaskPriSetOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    UINT32 tid = 0;
    TSK_INIT_PARAM_S param;
    FzParamInit(&param, "FzT", (TSK_ENTRY_FUNC)FzTaskEntry);
    if (LOS_TaskCreate(&tid, &param) != LOS_OK) { return 0; }
    UINT32 mId = FuzzGuardTaskId(DtfuzzRdU32(data, size, 0), tid);
    (VOID)LOS_TaskPriSet(mId, (UINT16)(DtfuzzRdU32(data, size, 4) % 32));
    (VOID)LOS_TaskDelete(tid);
    return 0;
}
static const UINT8 kTaskPriSetSeed[] = { 0x00, 0, 0, 0, 0x0A, 0, 0, 0 };
static const DtfuzzTarget kTaskPriSet = {
    "task_priset", TaskPriSetOneInput, kTaskPriSetSeed, sizeof(kTaskPriSetSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskPriSet, "ItDtfuzzLosTaskPriSet", kTaskPriSet, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

/* ---- task_resume: suspend 自建 + resume 变异句柄 ---- */
static int TaskResumeOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 tid = 0;
    TSK_INIT_PARAM_S param;
    FzParamInit(&param, "FzT", (TSK_ENTRY_FUNC)FzTaskEntry);
    if (LOS_TaskCreate(&tid, &param) != LOS_OK) { return 0; }
    UINT32 mId = FuzzGuardTaskId(DtfuzzRdU32(data, size, 0), tid);
    (VOID)LOS_TaskSuspend(tid);
    (VOID)LOS_TaskResume(mId);
    (VOID)LOS_TaskResume(tid); /* 兜底：确保未挂起再删 */
    (VOID)LOS_TaskDelete(tid);
    return 0;
}
static const UINT8 kTaskResumeSeed[] = { 0x00, 0, 0, 0 };
static const DtfuzzTarget kTaskResume = {
    "task_resume", TaskResumeOneInput, kTaskResumeSeed, sizeof(kTaskResumeSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskResume, "ItDtfuzzLosTaskResume", kTaskResume, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

/* ---- task_suspend: suspend 变异句柄 + resume 自建 ---- */
static int TaskSuspendOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 tid = 0;
    TSK_INIT_PARAM_S param;
    FzParamInit(&param, "FzT", (TSK_ENTRY_FUNC)FzTaskEntry);
    if (LOS_TaskCreate(&tid, &param) != LOS_OK) { return 0; }
    UINT32 mId = FuzzGuardTaskId(DtfuzzRdU32(data, size, 0), tid);
    (VOID)LOS_TaskSuspend(mId);
    (VOID)LOS_TaskResume(tid);
    (VOID)LOS_TaskDelete(tid);
    return 0;
}
static const UINT8 kTaskSuspendSeed[] = { 0x00, 0, 0, 0 };
static const DtfuzzTarget kTaskSuspend = {
    "task_suspend", TaskSuspendOneInput, kTaskSuspendSeed, sizeof(kTaskSuspendSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskSuspend, "ItDtfuzzLosTaskSuspend", kTaskSuspend, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

/* ---- task_backtrace: 打印重，降档 ---- */
static int TaskBackTraceOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 tid = 0;
    TSK_INIT_PARAM_S param;
    FzParamInit(&param, "FzT", (TSK_ENTRY_FUNC)FzTaskEntry);
    if (LOS_TaskCreate(&tid, &param) != LOS_OK) { return 0; }
    UINT32 mId = FuzzGuardTaskId(DtfuzzRdU32(data, size, 0), tid);
    (VOID)LOS_TaskBackTrace(mId);
    (VOID)LOS_TaskDelete(tid);
    return 0;
}
static const UINT8 kTaskBackTraceSeed[] = { 0x00, 0, 0, 0 };
static const DtfuzzTarget kTaskBackTrace = {
    "task_backtrace", TaskBackTraceOneInput, kTaskBackTraceSeed, sizeof(kTaskBackTraceSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTaskBackTrace, "ItDtfuzzLosTaskBackTrace", kTaskBackTrace, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

VOID ItSuiteDtfuzzLosTask(VOID)
{
    ItDtfuzzLosTaskCreate();
    ItDtfuzzLosTaskCreateOnly();
    ItDtfuzzLosTaskDelete();
    ItDtfuzzLosTaskJoin();
    ItDtfuzzLosTaskLockUnlock();
    ItDtfuzzLosTaskPriGet();
    ItDtfuzzLosTaskPriSet();
    ItDtfuzzLosTaskResume();
    ItDtfuzzLosTaskSuspend();
    ItDtfuzzLosTaskBackTrace();
}
