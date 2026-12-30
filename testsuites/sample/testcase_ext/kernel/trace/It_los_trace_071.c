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
#include "It_los_trace.h"
#include "It_los_trace_scn.h"


static UINT32 Scn071FireA(UINT32 arg)
{
    UINT32 i;
    UINT32 cap = (UINT32)arg;
    UINT32 total = 256 + cap + 100;
    for (i = 0; i < total; i++) {
        LOS_TRACE_EASY(0x7, 0xA000 + i);
    }
    g_traceFlag[0]++;
    LOS_TaskDelay(100);
    return 0;
}

#if TRACE_SCN_SMP_DUALCORE
static UINT32 Scn071FireB(UINT32 arg)
{
    UINT32 i;
    UINT32 cap = (UINT32)arg;
    UINT32 total = 256 + cap + 100;
    for (i = 0; i < total; i++) {
        LOS_TRACE_EASY(0x7, 0xB000 + i);
    }
    g_traceFlag[0]++;
    LOS_TaskDelay(100);
    return 0;
}
#endif

/* Summary: TraceRecordGet (from a helper task); expects OK/cap/TRUE, head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 cap;
    UINT32 aTid = (UINT32)-1;
    UINT32 bTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 order[128];
    UINT32 ordCnt;
    UINT32 k;

    g_traceFlag[0] = 0;

    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;

    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    taskParam.uwArg = cap;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn071FireB;
    taskParam.pcName = "scn071B";
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
#else
    (VOID)bTid;
#endif

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn071FireA;
    taskParam.pcName = "scn071A";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&aTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] < ((TRACE_SCN_SMP_DUALCORE != 0) ? 2 : 1)) &&
           ((LOS_TickCountGet() - startTick) < 50)) {
    }

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), cap, cap, EXIT);

    ordCnt = TraceScnSortedIdx(frames, frameCnt, order, 128);
    ICUNIT_GOTO_EQUAL(ordCnt, cap, ordCnt, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType != 0) {
            ICUNIT_GOTO_EQUAL(frames[i].eventType, TRACE_USER_DEFAULT_FLAG | 0x7, frames[i].eventType, EXIT);
        }
    }

    for (k = 1; k < ordCnt; k++) {
        ICUNIT_GOTO_EQUAL(frames[order[k]].eventCount - frames[order[k - 1]].eventCount, 1, k, EXIT);
    }

    for (k = 1; k < ordCnt; k++) {
        const TraceEventFrame *prev = &frames[order[k - 1]];
        const TraceEventFrame *cur = &frames[order[k]];
        if (((UINT32)prev->identity & 0xF000u) == ((UINT32)cur->identity & 0xF000u)) {
            ICUNIT_GOTO_EQUAL((UINT32)cur->identity >= (UINT32)prev->identity, TRUE, k, EXIT);
        }
    }

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace071(VOID)
{
    TEST_ADD_CASE("ItLosTrace071", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
