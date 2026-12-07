/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided the following conditions:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of the conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor that of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS
 * OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL
 * THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT
 * OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

/*
 * @tc.name      ItLosTrace064
 * @tc.desc      双核亲和任务与用户事件的逐帧核归属。
 * @tc.coverage branch: OsTraceEnqueue CORE_MSG(cpuId=ArchCurrCpuid 入队时刻取值, los_trace.c:143)
 */

/* 用例简要描述: 双核亲和任务与用户事件的逐帧核归属（cpuId 逐帧正确、单核退化恒 0）
 * 1) 归一化会话: Stop→Reset→MaskSet(SEM, EASY 恒过且滤内核族帧)→Start;
 * 2) 双核: 创建绑核 0/1 的两发射任务(优先级高于本任务), 各发 30 条带参 EASY(0x7),
 *    identity 0xA000+i / 0xB000+i 双族可分流, 有界等双发完成;
 * 3) Stop 封窗→dump→帧遍历: 逐帧按 identity 族断言 cpuId(0 族==0/1 族==1),
 *    params[0] 与 identity 逐帧对账, 族计数各 30;
 * 4) 单核退化: 单助手发 30 条, 全帧 cpuId==0;
 * 5) 通用清理: 删停车任务→Reset→恢复默认掩码→Start。 */

static volatile UINT32 g_scn064Done;

static UINT32 Scn064FireA(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 30; i++) { /* 30: 每族事件数 */
        LOS_TRACE_EASY(0x7, 0xA000 + i, i);
    }
    g_scn064Done++;
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}

#if TRACE_SCN_SMP_DUALCORE
static UINT32 Scn064FireB(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 30; i++) { /* 30: 每族事件数 */
        LOS_TRACE_EASY(0x7, 0xB000 + i, i);
    }
    g_scn064Done++;
    LOS_TaskDelay(100); /* 100: 停车, 由清理段删除 */
    return 0;
}
#endif

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 aTid = (UINT32)-1;
    UINT32 bTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 cntA = 0;
    UINT32 cntB = 0;
    UINT32 total;

    g_scn064Done = 0;

    /* 步骤1: 归一化会话(SEM 掩码: EASY 恒过且内核族帧/Start 基线帧全滤) */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 创建发射任务(优先级 24 高于本任务 25, 创建即抢占起跑) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn064FireA;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn064A";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&aTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

#if TRACE_SCN_SMP_DUALCORE
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn064FireB;
    taskParam.pcName = "scn064B";
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
#endif

    /* 有界等双发射完成(tick 上界自保护, C2) */
    startTick = LOS_TickCountGet();
    while ((g_scn064Done < ((TRACE_SCN_SMP_DUALCORE != 0) ? 2 : 1)) &&
           ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

    /* 步骤3: Stop 封窗(同步 flush lite 环)→dump→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    total = (TRACE_SCN_SMP_DUALCORE != 0) ? 60 : 30; /* 60: 双族 30+30; 单核退化 30 */
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), total, total, EXIT);
    for (i = 0; i < frameCnt; i++) {
        UINT32 idLow;
        if (frames[i].eventType == 0) {
            continue;
        }
        ICUNIT_GOTO_EQUAL(frames[i].eventType, TRACE_USER_DEFAULT_FLAG | 0x7, frames[i].eventType, EXIT);
        idLow = (UINT32)frames[i].identity & 0xF000u;
        if (idLow == 0xA000u) {
            cntA++;
            ICUNIT_GOTO_EQUAL(frames[i].params[0], (UINT32)frames[i].identity - 0xA000, frames[i].params[0], EXIT);
            ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[i], 0), TRUE, 0, EXIT);
#if TRACE_SCN_SMP_DUALCORE
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), aTid, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
#endif
        } else if (idLow == 0xB000u) {
            cntB++;
            ICUNIT_GOTO_EQUAL(frames[i].params[0], (UINT32)frames[i].identity - 0xB000, frames[i].params[0], EXIT);
#if TRACE_SCN_SMP_DUALCORE
            ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[i], 1), TRUE, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), bTid, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
#endif
        } else {
            ICUNIT_GOTO_EQUAL(0, 1, 0, EXIT); /* 窗内不允许族外帧 */
        }
    }
    ICUNIT_GOTO_EQUAL(cntA, 30, cntA, EXIT);
#if TRACE_SCN_SMP_DUALCORE
    ICUNIT_GOTO_EQUAL(cntB, 30, cntB, EXIT);
#else
    ICUNIT_GOTO_EQUAL(cntB, 0, cntB, EXIT);
#endif

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace064(VOID)
{
    TEST_ADD_CASE("ItLosTrace064", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
