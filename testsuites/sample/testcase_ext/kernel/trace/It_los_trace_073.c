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


static UINT32 Scn073Load(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 30; i++) {
        LOS_TRACE_EASY(0x7, 0xD000 + i);
    }
    g_traceFlag[0] = 1;
    LOS_TaskDelay(100);
    return 0;
}

/* Summary: TraceStop/TRACE_EASY/TraceRecordDump/TraceRecordGet; expects OK/cntBefore/TRUE, head!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loadTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 order[128];
    UINT32 ordCnt;
    UINT32 cntBefore;
    UINT32 k;

    g_traceFlag[0] = 0;

    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn073Load;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn073L";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
#endif
    ret = LOS_TaskCreate(&loadTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();

    LOS_TRACE_EASY(0x7, 0xDFFF);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] < 1) && ((LOS_TickCountGet() - startTick) < 50)) {
    }

    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    cntBefore = TraceScnCountValid(frames, frameCnt);

    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), cntBefore, cntBefore, EXIT);

    ordCnt = TraceScnSortedIdx(frames, frameCnt, order, 128);
    ICUNIT_GOTO_EQUAL(ordCnt, cntBefore, ordCnt, EXIT);
    for (k = 0; k < ordCnt; k++) {
        ICUNIT_GOTO_EQUAL(frames[order[k]].eventType, TRACE_USER_DEFAULT_FLAG | 0x7, k, EXIT);
        ICUNIT_GOTO_EQUAL(frames[order[k]].identity != 0xDFFF, TRUE, k, EXIT);
        ICUNIT_GOTO_EQUAL(((UINT32)frames[order[k]].identity >= 0xD000) &&
                          ((UINT32)frames[order[k]].identity < 0xD01E), TRUE, k, EXIT);
    }
#if TRACE_SCN_SMP_DUALCORE
    ICUNIT_GOTO_EQUAL((cntBefore <= 30), TRUE, cntBefore, EXIT);
#else
    ICUNIT_GOTO_EQUAL(cntBefore, 30, cntBefore, EXIT);
#endif
    for (k = 1; k < ordCnt; k++) {
        ICUNIT_GOTO_EQUAL(frames[order[k]].eventCount - frames[order[k - 1]].eventCount, 1, k, EXIT);
    }

EXIT:
    (VOID)LOS_TaskDelete(loadTid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace073(VOID)
{
    TEST_ADD_CASE("ItLosTrace073", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
