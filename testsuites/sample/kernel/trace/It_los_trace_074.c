/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

/*
 * @tc.name      ItLosTrace074
 * @tc.desc      跨核掩码生效与可见性（g_traceMask 非 volatile 红光候选 O1）。
 * @tc.coverage branch: LOS_TraceEventMaskSet 跨核写读可见性(los_trace.c:51-53, g_traceMask 非 volatile)
 */

static UINT32 Scn074Firer(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    (VOID)LOS_SemPend(g_traceSem[0], 100); /* 100: 有界等待启动指令 */
    for (i = 0; i < 5; i++) { /* 5: 前置标记数 */
        LOS_TRACE_EASY(0x7, 0xE000 + i);
    }
    g_traceFlag[0] = 1;
    (VOID)LOS_SemPend(g_traceSem[1], 100); /* 100: 有界等待回执(经内核锁同步边界) */
    for (i = 0; i < 5; i++) { /* 5: 后置标记数 */
        LOS_TRACE_EASY(0x7, 0xE100 + i);
    }
    g_traceFlag[1] = 1;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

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

    /* 步骤1: 归一化会话(TASK 掩码: EASY 恒过, SEM/TASK 族帧入窗不干扰按 identity 审计) */
    ret = TraceScnSessionBegin(TRACE_TASK_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_traceSem[1]);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 发射任务(双核绑核 1) */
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

    /* 有界等前置标记发射完成 */
    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] < 1) && ((LOS_TickCountGet() - startTick) < 20)) { /* 20: tick 上界 */
    }

    /* 步骤3: 本核置空掩码后回发 ack——MaskSet(0) 返回先于对端后置标记发射(内核锁同步边界) */
    LOS_TraceEventMaskSet(0);
    (VOID)LOS_SemPost(g_traceSem[1]);

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[1] < 1) && ((LOS_TickCountGet() - startTick) < 20)) { /* 20: tick 上界 */
    }

    /* 步骤4: Stop 封窗→遍历 */
    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (k = 0; k < frameCnt; k++) {
        if (frames[k].eventType != (TRACE_USER_DEFAULT_FLAG | 0x7)) {
            continue; /* 窗内非 EASY 帧(TASK 族上下文切换帧等)不参与掩码审计 */
        }
        if (((UINT32)frames[k].identity >= 0xE000) && ((UINT32)frames[k].identity <= 0xE004)) {
            cntPre++;
        } else if (((UINT32)frames[k].identity >= 0xE100) && ((UINT32)frames[k].identity <= 0xE104)) {
            cntPost++;
        }
    }

    /* 前置标记恰 5 条在窗(MaskSet(0) 之前正常入窗) */
    ICUNIT_GOTO_EQUAL(cntPre, 5, cntPre, EXIT);
    /* 【期望契约/红光候选 O1】后置标记恰 0 条——MaskSet(0) 返回后对端核发射路径必须被掩蔽 */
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
