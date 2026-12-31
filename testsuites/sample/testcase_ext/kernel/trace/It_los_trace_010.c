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


static UINT32 Scn010TaskW(UINT32 arg)
{
    UINT64 startTick;
    (VOID)arg;
    LOS_TaskDelay(2);
    startTick = LOS_TickCountGet();
    while ((LOS_TickCountGet() - startTick) < 8) {
    }
    (VOID)LOS_SemPost(g_traceSem[0]);
    LOS_TaskDelay(100);
    return 0;
}

static BOOL Scn010HiPrioPierce(const TraceEventFrame *frames, UINT32 frameCnt, UINT32 lo, UINT32 hi,
                               UINT32 wPrio)
{
    UINT32 k;
    for (k = lo + 1; (k < frameCnt) && (k < hi); k++) {
        if (frames[k].eventType != TASK_SWITCH) {
            continue;
        }
        if ((frames[k].params[0] < wPrio) || (frames[k].params[2] < wPrio)) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Summary: Trace; expects OK/TRUE/&frames[rotIdx[i]]), frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 w1Tid = (UINT32)-1;
    UINT32 w2Tid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 rotIdx[8];
    UINT32 rotCnt = 0;
    UINT32 i;
    UINT32 wPrio = TASK_PRIO_TEST - 10;

    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = TraceScnTaskCreate("scn010W1", (TSK_ENTRY_FUNC)Scn010TaskW, (wPrio),
                             (TASK_STACK_SIZE_TEST), &w1Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = TraceScnTaskCreate("scn010W2", (TSK_ENTRY_FUNC)Scn010TaskW, (wPrio),
                             (TASK_STACK_SIZE_TEST), &w2Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SemPend(g_traceSem[0], 200);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_traceSem[0], 200);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (i = 0; (i < frameCnt) && (rotCnt < 8); i++) {
        if ((frames[i].eventType != TASK_SWITCH) ||
            (frames[i].params[1] != OS_TASK_STATUS_READY)) {
            continue;
        }
        if (((TRACE_SCN_TID_OF(frames[i].curTask) == w1Tid) && (TRACE_SCN_TID_OF(frames[i].identity) == w2Tid)) ||
            ((TRACE_SCN_TID_OF(frames[i].curTask) == w2Tid) && (TRACE_SCN_TID_OF(frames[i].identity) == w1Tid))) {
            rotIdx[rotCnt] = (INT32)i;
            rotCnt++;
        }
    }

    ICUNIT_GOTO_NOT_EQUAL(rotCnt < 2, TRUE, rotCnt, EXIT);
    for (i = 0; i < rotCnt; i++) {
        ICUNIT_GOTO_EQUAL(frames[rotIdx[i]].params[0], wPrio, frames[rotIdx[i]].params[0], EXIT);
        ICUNIT_GOTO_EQUAL(frames[rotIdx[i]].params[2], wPrio, frames[rotIdx[i]].params[2], EXIT);
        if (i > 0) {
            if (TRACE_SCN_TID_OF(frames[rotIdx[i]].curTask) ==
                TRACE_SCN_TID_OF(frames[rotIdx[i - 1]].identity)) {
                ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[rotIdx[i]].curTask),
                                  TRACE_SCN_TID_OF(frames[rotIdx[i - 1]].identity),
                                  frames[rotIdx[i]].curTask, EXIT);
            } else {
                ret = (UINT32)Scn010HiPrioPierce(frames, frameCnt, (UINT32)rotIdx[i - 1],
                                                 (UINT32)rotIdx[i], wPrio);
                ICUNIT_GOTO_EQUAL(ret, TRUE, ret, EXIT);
                continue;
            }
            ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[rotIdx[i - 1]], &frames[rotIdx[i]]), TRUE, i, EXIT);
            ret = (UINT32)TraceScnAfter(frames, frameCnt, &frames[rotIdx[i - 1]],
                                        TASK_RESUME, frames[rotIdx[i]].curTask);
            ICUNIT_GOTO_NOT_EQUAL(ret, (UINT32)-1, ret, EXIT);
        }
    }

EXIT:
    (VOID)LOS_TaskDelete(w1Tid);
    (VOID)LOS_TaskDelete(w2Tid);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace010(VOID)
{
    TEST_ADD_CASE("ItLosTrace010", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
