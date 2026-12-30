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


static UINT32 Scn067Waiter(UINT32 arg)
{
    UINT32 ret;
    (VOID)arg;
    LOS_TRACE_EASY(0x7, 0x9001);
    g_traceFlag[0] = 1;
    ret = LOS_SemPend(g_traceSem[1], 100);
    if (ret == LOS_OK) {
        LOS_TRACE_EASY(0x7, 0x9002);
    }
    g_traceFlag[1] = 1;
    LOS_TaskDelay(100);
    return 0;
}

static UINT32 Scn067Poster(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[0], 100);
    (VOID)LOS_SemPost(g_traceSem[1]);
    g_traceFlag[2] = 1;
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: TRACE_EASY (from a helper task); expects OK/TRUE/&frames[idxPend])/..., frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 waiterTid = (UINT32)-1;
    UINT32 posterTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxPre, idxPend, idxPost, idxPostMk;

    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;
    g_traceFlag[2] = 0;

    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[1]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn067Waiter;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn067W";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
#endif
    ret = LOS_TaskCreate(&waiterTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] < 1) && ((LOS_TickCountGet() - startTick) < 20)) {
    }

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn067Poster;
    taskParam.pcName = "scn067P";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&posterTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TaskDelay(2);
    (VOID)LOS_SemPost(g_traceSem[0]);

    startTick = LOS_TickCountGet();
    while (((g_traceFlag[1] < 1) || (g_traceFlag[2] < 1)) &&
           ((LOS_TickCountGet() - startTick) < 50)) {
    }

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxPre = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0x9001, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxPre, -1, idxPre, EXIT);
    idxPend = TraceScnIndex(frames, frameCnt, SEM_PEND, g_traceSem[1], 0);
    ICUNIT_GOTO_NOT_EQUAL(idxPend, -1, idxPend, EXIT);
    idxPost = TraceScnIndex(frames, frameCnt, SEM_POST, g_traceSem[1], 0);
    ICUNIT_GOTO_NOT_EQUAL(idxPost, -1, idxPost, EXIT);
    idxPostMk = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0x9002, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxPostMk, -1, idxPostMk, EXIT);

    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPre].curTask),
                      waiterTid,
                      TRACE_SCN_TID_OF(frames[idxPre].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPend].curTask),
                      waiterTid,
                      TRACE_SCN_TID_OF(frames[idxPend].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPostMk].curTask),
                      waiterTid,
                      TRACE_SCN_TID_OF(frames[idxPostMk].curTask),
                      EXIT);
#if TRACE_SCN_SMP_DUALCORE
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPre], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPend], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostMk], 1), TRUE, 0, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPre], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPend], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostMk], 0), TRUE, 0, EXIT);
#endif

    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPost].curTask),
                      posterTid,
                      TRACE_SCN_TID_OF(frames[idxPost].curTask),
                      EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPost], 0), TRUE, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPre], &frames[idxPend]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPend], &frames[idxPost]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPost], &frames[idxPostMk]), TRUE, 0, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(waiterTid);
    (VOID)LOS_TaskDelete(posterTid);
    (VOID)LOS_SemDelete(g_traceSem[1]);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace067(VOID)
{
    TEST_ADD_CASE("ItLosTrace067", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
