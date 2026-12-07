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
 * @tc.name      ItLosTrace067
 * @tc.desc      跨核唤醒因果链：核1阻塞→核0 Post→核1恢复的全局序重建。
 * @tc.coverage branch: SEM_PEND/POST 埋点 + CORE_MSG cpuId + eventCount 跨核因果序
 */

/* 用例简要描述: 跨核唤醒因果链：核1阻塞→核0 Post→核1恢复的全局序重建
 * 1) 归一化会话: MaskSet(SEM)→Stop→Reset→Start; 建 wake/go 两信号量(初值 0);
 * 2) 建等待者(双核绑核 1): 发 EASY 阻塞前标记(0x9001)并置就绪标志→SemPend(wake)→
 *    唤醒后发 EASY 恢复标记(0x9002);
 * 3) 本任务有界等就绪标志→建投递者(双核绑核 0): pend(go)→SemPost(wake);
 * 4) 让 2 tick 确保等待者已入 PEND 阻塞, 再 post(go) 触发跨核唤醒(时序容差, C3);
 * 5) Stop 封窗→遍历: SEM_PEND 帧 cpuId==等待者核/curTask==等待者、SEM_POST 帧 cpuId==投递者核/
 *    curTask==投递者, eventCount 序: 阻塞前标记<PEND<POST<恢复标记(跨核因果链可重建);
 * 6) 单核退化: 双角色不绑核, 全帧 cpuId==0, 同序断言; 通用清理。 */

static UINT32 g_scn067WakeSem;
static UINT32 g_scn067GoSem;
static volatile UINT32 g_scn067PreDone;
static volatile UINT32 g_scn067WaiterDone;
static volatile UINT32 g_scn067PosterDone;

static UINT32 Scn067Waiter(UINT32 arg)
{
    UINT32 ret;
    (VOID)arg;
    LOS_TRACE_EASY(0x7, 0x9001); /* 阻塞前标记 */
    g_scn067PreDone = 1;
    ret = LOS_SemPend(g_scn067WakeSem, 100); /* 100: 有界等待 */
    if (ret == LOS_OK) {
        LOS_TRACE_EASY(0x7, 0x9002); /* 恢复标记 */
    }
    g_scn067WaiterDone = 1;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Scn067Poster(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn067GoSem, 100); /* 100: 有界等待启动指令 */
    (VOID)LOS_SemPost(g_scn067WakeSem);
    g_scn067PosterDone = 1;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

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

    g_scn067PreDone = 0;
    g_scn067WaiterDone = 0;
    g_scn067PosterDone = 0;

    /* 步骤1: 归一化会话 + 信号量 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_scn067WakeSem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_scn067GoSem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 等待者 */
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

    /* 有界等阻塞前标记就绪 */
    startTick = LOS_TickCountGet();
    while ((g_scn067PreDone < 1) && ((LOS_TickCountGet() - startTick) < 20)) { /* 20: tick 上界 */
    }

    /* 步骤3: 投递者 */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn067Poster;
    taskParam.pcName = "scn067P";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&posterTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 让 2 tick 确保等待者已入 PEND 阻塞, 再触发投递 */
    LOS_TaskDelay(2);
    (VOID)LOS_SemPost(g_scn067GoSem);

    startTick = LOS_TickCountGet();
    while (((g_scn067WaiterDone < 1) || (g_scn067PosterDone < 1)) &&
           ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

    /* 步骤5: Stop 封窗→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    idxPre = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0x9001, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxPre, -1, idxPre, EXIT);
    idxPend = TraceScnIndex(frames, frameCnt, SEM_PEND, g_scn067WakeSem, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxPend, -1, idxPend, EXIT);
    idxPost = TraceScnIndex(frames, frameCnt, SEM_POST, g_scn067WakeSem, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxPost, -1, idxPost, EXIT);
    idxPostMk = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0x9002, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxPostMk, -1, idxPostMk, EXIT);

    /* 等待者帧核归属: 阻塞前标记/PEND/恢复标记帧 curTask==等待者 */
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPre].curTask), waiterTid, TRACE_SCN_TID_OF(frames[idxPre].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPend].curTask), waiterTid, TRACE_SCN_TID_OF(frames[idxPend].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPostMk].curTask), waiterTid, TRACE_SCN_TID_OF(frames[idxPostMk].curTask), EXIT);
#if TRACE_SCN_SMP_DUALCORE
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPre], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPend], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostMk], 1), TRUE, 0, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPre], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPend], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostMk], 0), TRUE, 0, EXIT);
#endif

    /* 投递者帧核归属: POST 帧 curTask==投递者且在投递者核 */
    ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[idxPost].curTask), posterTid, TRACE_SCN_TID_OF(frames[idxPost].curTask), EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPost], 0), TRUE, 0, EXIT);

    /* 跨核因果链: 阻塞前标记 < PEND < POST < 恢复标记(eventCount 全局序重建) */
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPre], &frames[idxPend]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPend], &frames[idxPost]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPost], &frames[idxPostMk]), TRUE, 0, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(waiterTid);
    (VOID)LOS_TaskDelete(posterTid);
    (VOID)LOS_SemDelete(g_scn067WakeSem);
    (VOID)LOS_SemDelete(g_scn067GoSem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace067(VOID)
{
    TEST_ADD_CASE("ItLosTrace067", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
