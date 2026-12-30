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


static UINT32 Scn075Ctrl(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[0], 100);
    LOS_TraceStop();
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    g_traceRec[0] = LOS_TraceStart();
    g_traceFlag[0] = 1;
    LOS_TRACE_EASY(0x7, 0xC001);
    g_traceFlag[1] = 1;
    LOS_TaskDelay(100);
    return 0;
}

static UINT32 Scn075Load(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[1], 100);
    for (i = 0; i < 5; i++) {
        LOS_TRACE_EASY(0x7, 0xD000 + i);
    }
    g_traceFlag[2] = 1;
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: TraceStop/TRACE_EASY/TraceRecordDump/TraceRecordGet; expects OK/ctrlTid/loadTid/..., head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 ctrlTid = (UINT32)-1;
    UINT32 loadTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 cntCtrl = 0;
    UINT32 cntLoad = 0;
    UINT32 k;

    g_traceRec[0] = (UINT32)-1;
    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;
    g_traceFlag[2] = 0;

    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[1]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn075Ctrl;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn075C";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
#endif
    ret = LOS_TaskCreate(&ctrlTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_SemPost(g_traceSem[0]);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] < 1) && ((LOS_TickCountGet() - startTick) < 20)) {
    }

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn075Load;
    taskParam.pcName = "scn075L";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&loadTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_SemPost(g_traceSem[1]);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[2] < 1) && ((LOS_TickCountGet() - startTick) < 20)) {
    }

    LOS_TraceStop();
    LOS_TRACE_EASY(0x7, 0xDFFF);
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (k = 0; k < frameCnt; k++) {
        if (frames[k].eventType != (TRACE_USER_DEFAULT_FLAG | 0x7)) {
            continue;
        }
        if (TRACE_SCN_TID_OF(frames[k].identity) == 0xC001) {
            cntCtrl++;
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[k].curTask), ctrlTid, TRACE_SCN_TID_OF(frames[k].curTask), EXIT);
        } else if (TRACE_SCN_TID_OF(frames[k].identity) == 0xDFFF) {
            ICUNIT_GOTO_EQUAL(0, 1, 0, EXIT);
        } else if (((UINT32)frames[k].identity >= 0xD000) && ((UINT32)frames[k].identity <= 0xD004)) {
            cntLoad++;
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[k].curTask), loadTid, TRACE_SCN_TID_OF(frames[k].curTask), EXIT);
#if TRACE_SCN_SMP_DUALCORE
            ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[k], 0), TRUE, 0, EXIT);
#endif
        }
    }
    ICUNIT_GOTO_EQUAL(g_traceRec[0], LOS_OK, g_traceRec[0], EXIT);
    ICUNIT_GOTO_EQUAL(cntCtrl, 1, cntCtrl, EXIT);
    ICUNIT_GOTO_EQUAL(cntLoad, 5, cntLoad, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(ctrlTid);
    (VOID)LOS_TaskDelete(loadTid);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    (VOID)LOS_SemDelete(g_traceSem[1]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace075(VOID)
{
    TEST_ADD_CASE("ItLosTrace075", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
