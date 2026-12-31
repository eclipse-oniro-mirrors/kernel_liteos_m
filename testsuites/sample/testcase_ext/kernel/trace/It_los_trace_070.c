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


static UINT32 Scn070FireA(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 20; i++) {
        LOS_TRACE_EASY(0x7, 0xA000 + i, 0x5A5A0000u | i);
    }
    g_traceFlag[0]++;
    LOS_TaskDelay(100);
    return 0;
}

#if TRACE_SCN_SMP_DUALCORE
static UINT32 Scn070FireB(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 20; i++) {
        LOS_TRACE_EASY(0x7, 0xB000 + i, 0x5B5B0000u | i);
    }
    g_traceFlag[0]++;
    LOS_TaskDelay(100);
    return 0;
}
#endif

/* Summary: TRACE_EASY (from a helper task); expects OK/total/pLow/..., frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 aTid = (UINT32)-1;
    UINT32 bTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 order[128];
    UINT32 ordCnt;
    UINT32 total;
    UINT32 k;

    g_traceFlag[0] = 0;

    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn070FireB;
    taskParam.pcName = "scn070B";
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
#endif

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn070FireA;
    taskParam.pcName = "scn070A";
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

    total = (TRACE_SCN_SMP_DUALCORE != 0) ? 40 : 20;
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), total, total, EXIT);
    ordCnt = TraceScnSortedIdx(frames, frameCnt, order, 128);
    ICUNIT_GOTO_EQUAL(ordCnt, total, ordCnt, EXIT);

    for (k = 1; k < ordCnt; k++) {
        ICUNIT_GOTO_EQUAL(frames[order[k]].eventCount - frames[order[k - 1]].eventCount, 1, k, EXIT);
    }

    {
        UINT32 cntA = 0;
        UINT32 cntB = 0;
        for (k = 0; k < ordCnt; k++) {
            TraceEventFrame *f = &frames[order[k]];
            UINT32 idLow = (UINT32)f->identity & 0xFFFFu;
            UINT32 pLow = (UINT32)f->params[0] & 0xFFFFu;
            UINT32 pTag = (UINT32)f->params[0] & 0xFFFF0000u;
            ICUNIT_GOTO_EQUAL(f->eventType, TRACE_USER_DEFAULT_FLAG | 0x7, k, EXIT);
            if (idLow >= 0xA000u && idLow <= 0xA01Fu) {
                cntA++;
                ICUNIT_GOTO_EQUAL((idLow - 0xA000u), pLow, k, EXIT);
                ICUNIT_GOTO_EQUAL(pTag, 0x5A5A0000u, k, EXIT);
#if TRACE_SCN_SMP_DUALCORE
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(*f, 0), TRUE, k, EXIT);
#endif
            } else if (idLow >= 0xB000u && idLow <= 0xB01Fu) {
                cntB++;
                ICUNIT_GOTO_EQUAL((idLow - 0xB000u), pLow, k, EXIT);
                ICUNIT_GOTO_EQUAL(pTag, 0x5B5B0000u, k, EXIT);
#if TRACE_SCN_SMP_DUALCORE
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(*f, 1), TRUE, k, EXIT);
#endif
            } else {
                ICUNIT_GOTO_EQUAL(0, 1, 0, EXIT);
            }
        }
        ICUNIT_GOTO_EQUAL(cntA, 20, cntA, EXIT);
#if TRACE_SCN_SMP_DUALCORE
        ICUNIT_GOTO_EQUAL(cntB, 20, cntB, EXIT);
#else
        ICUNIT_GOTO_EQUAL(cntB, 0, cntB, EXIT);
#endif
    }

    for (k = 1; k < ordCnt; k++) {
        const TraceEventFrame *prev = &frames[order[k - 1]];
        const TraceEventFrame *cur = &frames[order[k]];
        if (((UINT32)prev->identity & 0xF000u) == ((UINT32)cur->identity & 0xF000u)) {
            ICUNIT_GOTO_EQUAL((UINT32)cur->identity > (UINT32)prev->identity, TRUE, k, EXIT);
        }
    }

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace070(VOID)
{
    TEST_ADD_CASE("ItLosTrace070", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
