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


static UINT32 Scn074Firer(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[0], 100);
    for (i = 0; i < 5; i++) {
        LOS_TRACE_EASY(0x7, 0xE000 + i);
    }
    g_traceFlag[0] = 1;
    (VOID)LOS_SemPend(g_traceSem[1], 100);
    for (i = 0; i < 5; i++) {
        LOS_TRACE_EASY(0x7, 0xE100 + i);
    }
    g_traceFlag[1] = 1;
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: TraceEventMaskSet (from a helper task)(0); expects OK, frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 firerTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 cntPre = 0;
    UINT32 cntPost = 0;
    UINT32 k;

    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[1]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn074Firer;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn074F";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
#endif
    ret = LOS_TaskCreate(&firerTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_SemPost(g_traceSem[0]);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] < 1) && ((LOS_TickCountGet() - startTick) < 20)) {
    }

    LOS_TraceEventMaskSet(0);
    (VOID)LOS_SemPost(g_traceSem[1]);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[1] < 1) && ((LOS_TickCountGet() - startTick) < 20)) {
    }

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (k = 0; k < frameCnt; k++) {
        if (frames[k].eventType != (TRACE_USER_DEFAULT_FLAG | 0x7)) {
            continue;
        }
        if (((UINT32)frames[k].identity >= 0xE000) && ((UINT32)frames[k].identity <= 0xE004)) {
            cntPre++;
        } else if (((UINT32)frames[k].identity >= 0xE100) && ((UINT32)frames[k].identity <= 0xE104)) {
            cntPost++;
        }
    }

    ICUNIT_GOTO_EQUAL(cntPre, 5, cntPre, EXIT);
    ICUNIT_GOTO_EQUAL(cntPost, 0, cntPost, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(firerTid);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    (VOID)LOS_SemDelete(g_traceSem[1]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace074(VOID)
{
    TEST_ADD_CASE("ItLosTrace074", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
