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


static UINT32 Scn068Holder(UINT32 arg)
{
    UINT32 ret;
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[0], 100);
    ret = LOS_MuxPend(g_traceMux, 100);
    if (ret == LOS_OK) {
        LOS_TRACE_EASY(0x7, 0xA001);
        g_traceFlag[1] = 1;
        (VOID)LOS_SemPend(g_traceSem[2], 100);
        (VOID)LOS_MuxPost(g_traceMux);
    }
    g_traceFlag[0] = 1;
    LOS_TaskDelay(100);
    return 0;
}

static UINT32 Scn068Waiter(UINT32 arg)
{
    UINT32 ret;
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[1], 100);
    ret = LOS_MuxPend(g_traceMux, 100);
    if (ret == LOS_OK) {
        LOS_TRACE_EASY(0x7, 0xB001);
        (VOID)LOS_MuxPost(g_traceMux);
    }
    g_traceFlag[2] = 1;
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: MuxCreate (from a helper task)(&g_traceMux); expects OK/TRUE/&frames[idxCrit])/..., frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 holderTid = (UINT32)-1;
    UINT32 waiterTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxPendH = -1;
    INT32 idxPendW = -1;
    INT32 idxPostH = -1;
    INT32 idxPostW = -1;
    INT32 idxCrit;
    INT32 idxGot;
    UINT32 i;

    g_traceFlag[1] = 0;
    g_traceFlag[0] = 0;
    g_traceFlag[2] = 0;

    ret = TraceScnSessionBegin(TRACE_MUX_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxCreate(&g_traceMux);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[1]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[2]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn068Holder;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn068H";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&holderTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_SemPost(g_traceSem[0]);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[1] < 1) && ((LOS_TickCountGet() - startTick) < 20)) {
    }

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn068Waiter;
    taskParam.pcName = "scn068W";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
#endif
    ret = LOS_TaskCreate(&waiterTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_SemPost(g_traceSem[1]);

    LOS_TaskDelay(1);
    (VOID)LOS_SemPost(g_traceSem[2]);

    startTick = LOS_TickCountGet();
    while (((g_traceFlag[0] < 1) || (g_traceFlag[2] < 1)) &&
           ((LOS_TickCountGet() - startTick) < 50)) {
    }

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if (frames[i].identity != g_traceMux) {
            continue;
        }
        if ((frames[i].eventType == MUX_PEND) && (TRACE_SCN_TID_OF(frames[i].curTask) == holderTid)) {
            idxPendH = (INT32)i;
        } else if ((frames[i].eventType == MUX_PEND) && (TRACE_SCN_TID_OF(frames[i].curTask) == waiterTid)) {
            idxPendW = (INT32)i;
        } else if ((frames[i].eventType == MUX_POST) && (TRACE_SCN_TID_OF(frames[i].curTask) == holderTid)) {
            idxPostH = (INT32)i;
        } else if ((frames[i].eventType == MUX_POST) && (TRACE_SCN_TID_OF(frames[i].curTask) == waiterTid)) {
            idxPostW = (INT32)i;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(idxPendH, -1, idxPendH, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxPendW, -1, idxPendW, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxPostH, -1, idxPostH, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxPostW, -1, idxPostW, EXIT);

    idxCrit = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0xA001, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxCrit, -1, idxCrit, EXIT);
    idxGot = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0xB001, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxGot, -1, idxGot, EXIT);

    ICUNIT_GOTO_EQUAL(frames[idxPendW].params[0], 1, frames[idxPendW].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPendW].params[1], holderTid, frames[idxPendW].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPendH].params[0], 0, frames[idxPendH].params[0], EXIT);

    ICUNIT_GOTO_EQUAL(frames[idxPostH].params[0], 1, frames[idxPostH].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPostH].params[1], holderTid, frames[idxPostH].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPostW].params[0], 1, frames[idxPostW].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPostW].params[1], waiterTid, frames[idxPostW].params[1], EXIT);

#if TRACE_SCN_SMP_DUALCORE
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPendH], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostH], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPendW], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostW], 1), TRUE, 0, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPendH], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostH], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPendW], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostW], 0), TRUE, 0, EXIT);
#endif

    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPendH], &frames[idxCrit]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxCrit], &frames[idxPendW]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPendW], &frames[idxPostH]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPostH], &frames[idxGot]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxGot], &frames[idxPostW]), TRUE, 0, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(holderTid);
    (VOID)LOS_TaskDelete(waiterTid);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    (VOID)LOS_SemDelete(g_traceSem[1]);
    (VOID)LOS_SemDelete(g_traceSem[2]);
    (VOID)LOS_MuxDelete(g_traceMux);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace068(VOID)
{
    TEST_ADD_CASE("ItLosTrace068", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
