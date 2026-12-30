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

#if (LOSCFG_KERNEL_SMP == 1)
#include "los_mp_pri.h"
#endif


static VOID Scn066HwiHandler(VOID *parm)
{
    (VOID)parm;
    TestHwiClear(HWI_NUM_TEST); /* the board TIMER1 level-irq: clear raw intr to avoid PLIC claim re-entry storm */
}

#if TRACE_SCN_SMP_DUALCORE
static volatile UINT32 g_scn066WakeupCnt;

static UINT32 Scn066WakeupTask(UINT32 arg)
{
    (VOID)arg;
    g_scn066WakeupCnt++;
    LOS_TaskDelay(100);
    return 0;
}
#endif

/* Summary: HwiEnable(HWI_NUM_TEST); expects OK/2/TRUE, frames!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 k;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 i;
    UINT32 vecA = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE;
#if TRACE_SCN_SMP_DUALCORE
    UINT64 startTick;
    UINT32 wakeTid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
#endif

    ret = TraceScnSessionBegin(TRACE_HWI_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn066HwiHandler, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (k = 0; k < 2; k++) {
        TestHwiTrigger(HWI_NUM_TEST);
        LOS_TaskDelay(1);
    }
    (VOID)TestHwiDelete(HWI_NUM_TEST);

#if TRACE_SCN_SMP_DUALCORE
    for (k = 0; k < 2; k++) {
        g_scn066WakeupCnt = 0;
        taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn066WakeupTask;
        taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
        taskParam.pcName = "scn066W";
        taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
        taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
        taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
        ret = LOS_TaskCreate(&wakeTid, &taskParam);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        startTick = LOS_TickCountGet();
        while ((g_scn066WakeupCnt < 1) && ((LOS_TickCountGet() - startTick) < 20)) {
        }
        (VOID)LOS_TaskDelete(wakeTid);
        LOS_TaskDelay(1);
    }
#endif

    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, vecA), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, vecA), 2, 2, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == HWI_RESPONSE_IN) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[i], 1), TRUE, i, EXIT);
        }
    }

#if TRACE_SCN_SMP_DUALCORE
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, LOS_MP_IPI_SCHEDULE), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, LOS_MP_IPI_SCHEDULE), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, LOS_MP_IPI_WAKEUP), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, LOS_MP_IPI_WAKEUP), 0, 0, EXIT);
#endif

    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, TRACE_SCN_TICK_VEC), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, TRACE_SCN_TICK_VEC), 0, 0, EXIT);

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
#if TRACE_SCN_SMP_DUALCORE
    (VOID)LOS_TaskDelete(wakeTid);
#endif
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace066(VOID)
{
    TEST_ADD_CASE("ItLosTrace066", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
