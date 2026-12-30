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
#include "It_los_lms.h"


#define LMS036_POOL_SIZE 512

static UINT64 g_lms036Pool[LMS036_POOL_SIZE / sizeof(UINT64)];
static CHAR g_lms036Dst[64];

static UINT32 g_lms036SemId;
static volatile UINT32 g_lms036TaskDone;

STATIC VOID Lms036TaskExit(VOID) __attribute__((noreturn));
STATIC VOID Lms036TaskExit(VOID)
{
    (VOID)LOS_TaskDelete(LOS_CurTaskIDGet());
    for (;;) {
        (VOID)LOS_TaskDelay(10);
    }
}

STATIC VOID Lms036TaskEntry(UINT32 param)
{
    (VOID)param;
    g_lms036TaskDone++;
    (VOID)LOS_SemPost(g_lms036SemId);
    Lms036TaskExit();
}

/* Summary: memmove(g_lms036Dst + 1); expects OK/(UINTPTR)NULL, realSize!=0. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 realSize;
    UINT32 taskId;
    TSK_INIT_PARAM_S taskParam = {0};
#ifdef LOSCFG_KERNEL_SMP
    taskParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif

    realSize = LOS_LmsAddCheckPool(g_lms036Pool, LMS036_POOL_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(realSize, 0, realSize, EXIT);

    (VOID)memset((VOID *)((UINTPTR)g_lms036Pool + 64), 0xAA, 32);
    LMS_FEED_WDT();
    (VOID)memcpy(g_lms036Dst, (VOID *)((UINTPTR)g_lms036Pool + 128), 32);
    LMS_FEED_WDT();

    (VOID)memset(g_lms036Dst, 0, sizeof(g_lms036Dst));
    (VOID)memcpy(g_lms036Dst, "hello", 6);
    (VOID)memmove(g_lms036Dst + 1, g_lms036Dst, 4);
    (VOID)strcpy(g_lms036Dst + 16, "abc");
    (VOID)strcat(g_lms036Dst + 16, "def");
    (VOID)strncpy(g_lms036Dst + 32, "xyz", 8);
    (VOID)strncat(g_lms036Dst + 32, "uvw", 3);

    ICUNIT_GOTO_EQUAL((UINTPTR)strcpy(NULL, "a"), (UINTPTR)NULL, (UINTPTR)NULL, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)strcat(NULL, "a"), (UINTPTR)NULL, (UINTPTR)NULL, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)strncpy(NULL, "a", 1), (UINTPTR)NULL, (UINTPTR)NULL, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)strncat(NULL, "a", 1), (UINTPTR)NULL, (UINTPTR)NULL, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)strcpy(g_lms036Dst, NULL), (UINTPTR)NULL, (UINTPTR)NULL, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)strcat(g_lms036Dst, NULL), (UINTPTR)NULL, (UINTPTR)NULL, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)strncpy(g_lms036Dst, NULL, 1), (UINTPTR)NULL, (UINTPTR)NULL, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)strncat(g_lms036Dst, NULL, 1), (UINTPTR)NULL, (UINTPTR)NULL, EXIT);

    g_lms036TaskDone = 0;
    ret = LOS_SemCreate(0, &g_lms036SemId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Lms036TaskEntry;
    taskParam.usTaskPrio = 10;
    taskParam.pcName = "Lms036Task";
    taskParam.uwStackSize = 0x800;
    taskParam.uwResved = LOS_TASK_ATTR_JOINABLE;
    ret = LOS_TaskCreate(&taskId, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT_DELSEM);

    ret = LOS_SemPend(g_lms036SemId, 100);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT_DELSEM);
    ICUNIT_GOTO_NOT_EQUAL(g_lms036TaskDone, 0, g_lms036TaskDone, EXIT_DELSEM);

    ret = LOS_TaskJoin(taskId, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT_DELSEM);

EXIT_DELSEM:
    (VOID)LOS_SemDelete(g_lms036SemId);
EXIT:
    LOS_LmsDelCheckPool(g_lms036Pool);
    return LOS_OK;
}

VOID ItLosLms036(void)
{
    TEST_ADD_CASE("ItLosLms036", TestCase, TEST_LOS, TEST_FN_KERNELEXT_LMS, TEST_LEVEL1, TEST_FUNCTION);
}
