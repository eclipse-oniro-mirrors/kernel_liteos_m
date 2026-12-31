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


#if (LOS_KERNEL_MULTI_HWI_TEST == 1)


static VOID Scn041HwiB(VOID *parm)
{
    (VOID)parm;
}

static VOID Scn041HwiA(VOID *parm)
{
    (VOID)parm;
    g_traceFlag[0] = 1;
    LOS_HwiTrigger(HWI_NUM_TEST2);
}

/* Summary: HwiEnable(HWI_NUM_TEST1); expects OK/TRUE/&frames[idxInA])/..., g_traceFlag[0]=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 vecA = (UINT32)HWI_NUM_TEST1 + TRACE_SCN_HWI_VEC_BASE;
    UINT32 vecB = (UINT32)HWI_NUM_TEST2 + TRACE_SCN_HWI_VEC_BASE;
    INT32 idxTrigA, idxInA, idxTrigB, idxInB, idxOutB, idxOutA;

    g_traceFlag[0] = 0;

    ret = TraceScnSessionBegin(TRACE_HWI_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_HwiCreate(HWI_NUM_TEST1, 2, 0, (HWI_PROC_FUNC)Scn041HwiA, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiCreate(HWI_NUM_TEST2, 1, 0, (HWI_PROC_FUNC)Scn041HwiB, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_HwiTrigger(HWI_NUM_TEST1);
    LOS_TaskDelay(1);
    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    (VOID)TestHwiDelete(HWI_NUM_TEST1);
    (VOID)TestHwiDelete(HWI_NUM_TEST2);

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxTrigA = TraceScnIndex(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST1, 0);
    idxInA = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecA, 0);
    idxTrigB = TraceScnIndex(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST2, 0);
    idxInB = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_IN, vecB, 0);
    idxOutB = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecB, 0);
    idxOutA = TraceScnIndex(frames, frameCnt, HWI_RESPONSE_OUT, vecA, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxTrigA, -1, idxTrigA, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxInA, -1, idxInA, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxTrigB, -1, idxTrigB, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxInB, -1, idxInB, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxOutB, -1, idxOutB, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxOutA, -1, idxOutA, EXIT);

    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTrigB], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxTrigA], 0), TRUE, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxTrigA], &frames[idxInA]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxInA], &frames[idxTrigB]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxTrigB], &frames[idxInB]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxInB], &frames[idxOutB]), TRUE, 0, EXIT);
    if (TraceScnBefore(&frames[idxOutB], &frames[idxOutA]) == TRUE) {
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxInA], &frames[idxInB]), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxInB], 1), TRUE, 0, EXIT);
    } else {
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxOutA], &frames[idxInB]), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxInB], 1), TRUE, 0, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[idxOutB], 1), TRUE, 0, EXIT);
    }

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST1);
    (VOID)TestHwiDelete(HWI_NUM_TEST2);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace041(VOID)
{
    TEST_ADD_CASE("ItLosTrace041", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOS_KERNEL_MULTI_HWI_TEST == 1 */
