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
 * cmsis/thread_dtfuzz.c -- CMSIS 线程族 5 目标（1:1 移植 sample/fuzz/cmsis/thread）。
 * CMSIS id 是指针（池地址域）：只操作 osThreadNew 自建 id，不做索引变异
 * （野 id 探针 S01/S10 留旧套件隔离闭环）。线程栈异步回收由引擎周期
 * 让渡（DTFUZZ_YIELD_EVERY）兜底。
 */

#include "dtfuzz.h"
#include "osTest.h"
#include "cmsis_os2.h"
#include "los_task.h"

static void FzCmsisThreadEntry(void *arg) { (VOID)arg; osDelay(1); }

/* ---- thread_new ---- */
static int ThreadNewOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    osThreadId_t tid = osThreadNew(FzCmsisThreadEntry, NULL, NULL);
    if (tid != NULL) { (VOID)osThreadTerminate(tid); }
    return 0;
}
static const UINT8 kThreadNewSeed[] = { 0x00 };
static const DtfuzzTarget kThreadNew = {
    "thread_new", ThreadNewOneInput, kThreadNewSeed, sizeof(kThreadNewSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisThreadNew, "ItDtfuzzCmsisThreadNew", kThreadNew, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

/* ---- thread_set_getpriority: prio 变异 ---- */
static int ThreadPriorityOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    osThreadId_t tid = osThreadNew(FzCmsisThreadEntry, NULL, NULL);
    if (tid == NULL) { return 0; }
    (VOID)osThreadSetPriority(tid, (osPriority_t)(DtfuzzRdU32(data, size, 0) % 56));
    (VOID)osThreadGetPriority(tid);
    (VOID)osThreadTerminate(tid);
    return 0;
}
static const UINT8 kThreadPrioritySeed[] = { 0x18, 0, 0, 0 };
static const DtfuzzTarget kThreadPriority = {
    "thread_set_getpriority", ThreadPriorityOneInput, kThreadPrioritySeed, sizeof(kThreadPrioritySeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisThreadPriority, "ItDtfuzzCmsisThreadPriority",
            kThreadPriority, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

/* ---- thread_suspend_resume ---- */
static int ThreadSuspendResumeOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    osThreadId_t tid = osThreadNew(FzCmsisThreadEntry, NULL, NULL);
    if (tid == NULL) { return 0; }
    (VOID)osThreadSuspend(tid);
    (VOID)osThreadResume(tid);
    (VOID)osThreadTerminate(tid);
    return 0;
}
static const UINT8 kThreadSuspendResumeSeed[] = { 0x00 };
static const DtfuzzTarget kThreadSuspendResume = {
    "thread_suspend_resume", ThreadSuspendResumeOneInput,
    kThreadSuspendResumeSeed, sizeof(kThreadSuspendResumeSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisThreadSuspendResume, "ItDtfuzzCmsisThreadSuspendResume",
            kThreadSuspendResume, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

/* ---- thread_flags_family: flags 变异 ---- */
static int ThreadFlagsOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    osThreadId_t tid = osThreadNew(FzCmsisThreadEntry, NULL, NULL);
    if (tid == NULL) { return 0; }
    (VOID)osThreadFlagsSet(tid, DtfuzzRdU32(data, size, 0) & 0xF);
    (VOID)osThreadFlagsGet();
    (VOID)osThreadFlagsWait(0x1, osFlagsWaitAny, 1);
    (VOID)osThreadFlagsClear(DtfuzzRdU32(data, size, 4) & 0xF);
    (VOID)osThreadTerminate(tid);
    return 0;
}
static const UINT8 kThreadFlagsSeed[] = { 0x01, 0, 0, 0, 0x01, 0, 0, 0 };
static const DtfuzzTarget kThreadFlags = {
    "thread_flags_family", ThreadFlagsOneInput, kThreadFlagsSeed, sizeof(kThreadFlagsSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisThreadFlags, "ItDtfuzzCmsisThreadFlags", kThreadFlags, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

/* ---- thread_get_family: getter 族 + joinable join ---- */
static int ThreadGetFamilyOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    osThreadId_t tid = osThreadNew(FzCmsisThreadEntry, NULL, NULL);
    if (tid == NULL) { return 0; }
    (VOID)osThreadGetName(tid);
    (VOID)osThreadGetState(tid);
    (VOID)osThreadGetId();
    (VOID)osThreadGetCount();
    (VOID)osThreadGetStackSize(tid);
    (VOID)osThreadGetStackSpace(tid);
    (VOID)osThreadYield();
    osThreadAttr_t at = {0};
    at.name = "FzJ";
    at.attr_bits = osThreadJoinable;
    osThreadId_t tj = osThreadNew(FzCmsisThreadEntry, NULL, &at);
    if (tj != NULL) { (VOID)osThreadJoin(tj); }
    (VOID)osThreadTerminate(tid);
    return 0;
}
static const UINT8 kThreadGetFamilySeed[] = { 0x00 };
static const DtfuzzTarget kThreadGetFamily = {
    "thread_get_family", ThreadGetFamilyOneInput, kThreadGetFamilySeed, sizeof(kThreadGetFamilySeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisThreadGetFamily, "ItDtfuzzCmsisThreadGetFamily",
            kThreadGetFamily, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

VOID ItSuiteDtfuzzCmsisThread(VOID)
{
    ItDtfuzzCmsisThreadNew();
    ItDtfuzzCmsisThreadPriority();
    ItDtfuzzCmsisThreadSuspendResume();
    ItDtfuzzCmsisThreadFlags();
    ItDtfuzzCmsisThreadGetFamily();
}
