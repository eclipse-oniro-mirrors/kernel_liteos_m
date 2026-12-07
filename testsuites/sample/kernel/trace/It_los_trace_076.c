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
 * @tc.name      ItLosTrace076
 * @tc.desc      对象表跨核并发配对审计（同锁安全性：无孤儿无互踩）。
 * @tc.coverage branch: OsTraceObjAdd/TASK_CREATE/TASK_DELETE 埋点 + 对象表同锁(los_trace_pri.h)
 */

/* 用例简要描述: 对象表跨核并发配对审计（同锁安全性：无孤儿无互踩）
 * 1) 归一化会话: MaskSet(TASK)→Stop→Reset→Start; 建 go 信号量(初值 2);
 * 2) 双核: 绑核 0/1 两任务各 pend(go) 后同窗口并发各创建 3 个停车子任务(优先级 26)并逐个删除;
 * 3) Stop 封窗→遍历: 按 curTask 过滤两助手各自经手的 TASK_CREATE/TASK_DELETE 帧,
 *    每侧各恰 3/3 且 identity 集合两两相等(配对率 100% 无孤儿);
 *    各帧核归属: 核 0 助手经手帧 cpuId==0、核 1 助手帧 cpuId==1(同锁下索引无互踩);
 * 4) 单核退化: 单助手 3 子任务同口径(单核版配对审计);
 * 5) 通用清理。 */

static UINT32 g_scn076GoSem;
static volatile UINT32 g_scn076Done;
static UINT32 g_scn076ChildA[3]; /* 3: 每侧子任务数 */
#if TRACE_SCN_SMP_DUALCORE
static UINT32 g_scn076ChildB[3]; /* 3: 每侧子任务数 */
#endif

static UINT32 Scn076Child(UINT32 arg)
{
    (VOID)arg;
    LOS_TaskDelay(100); /* 100: 停车, 由父助手删除 */
    return 0;
}

static UINT32 Scn076ParentA(UINT32 arg)
{
    UINT32 ret;
    UINT32 i;
    TSK_INIT_PARAM_S taskParam = {0};
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn076GoSem, 100); /* 100: 有界等待启动指令 */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn076Child;
    taskParam.usTaskPrio = TASK_PRIO_TEST + 1; /* 26: 低于本任务不干扰 */
    taskParam.pcName = "scn076CA"; /* 子任务名必设: pcName==NULL 时 LOS_TaskCreate 报 NAME_EMPTY(los_task.c:873) */
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    for (i = 0; i < 3; i++) { /* 3: 子任务数 */
        ret = LOS_TaskCreate(&g_scn076ChildA[i], &taskParam);
        if (ret != LOS_OK) {
            break;
        }
    }
    for (i = 0; i < 3; i++) { /* 3: 子任务数 */
        (VOID)LOS_TaskDelete(g_scn076ChildA[i]);
    }
    g_scn076Done++;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

#if TRACE_SCN_SMP_DUALCORE
static UINT32 Scn076ParentB(UINT32 arg)
{
    UINT32 ret;
    UINT32 i;
    TSK_INIT_PARAM_S taskParam = {0};
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn076GoSem, 100); /* 100: 有界等待启动指令 */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn076Child;
    taskParam.usTaskPrio = TASK_PRIO_TEST + 1; /* 26 */
    taskParam.pcName = "scn076CB"; /* 子任务名必设: pcName==NULL 时创建报 NAME_EMPTY */
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    for (i = 0; i < 3; i++) { /* 3: 子任务数 */
        ret = LOS_TaskCreate(&g_scn076ChildB[i], &taskParam);
        if (ret != LOS_OK) {
            break;
        }
    }
    for (i = 0; i < 3; i++) { /* 3: 子任务数 */
        (VOID)LOS_TaskDelete(g_scn076ChildB[i]);
    }
    g_scn076Done++;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}
#endif

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 aTid = (UINT32)-1;
    UINT32 bTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 i;
    UINT32 k;

    g_scn076Done = 0;

    /* 步骤1: 归一化会话 + 信号量(计数 2: 双侧助手同时放行) */
    LOS_TraceEventMaskSet(TRACE_TASK_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(((TRACE_SCN_SMP_DUALCORE != 0) ? 2 : 1), &g_scn076GoSem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 双侧父助手(双核绑核 0/1; 单核退化仅 A 侧) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn076ParentA;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn076A";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&aTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

#if TRACE_SCN_SMP_DUALCORE
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn076ParentB;
    taskParam.pcName = "scn076B";
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
#endif

    startTick = LOS_TickCountGet();
    while ((g_scn076Done < ((TRACE_SCN_SMP_DUALCORE != 0) ? 2 : 1)) &&
           ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

    /* 步骤3: Stop 封窗→遍历(按 curTask 过滤各侧经手帧——父助手身份即经手者) */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    for (i = 0; i < 3; i++) { /* 3: A 侧子任务逐一配对审计(配对率 100%: 无孤儿无重复) */
        UINT32 hitCreate = 0;
        UINT32 hitDelete = 0;
        for (k = 0; k < frameCnt; k++) {
            if ((TRACE_SCN_TID_OF(frames[k].identity) != g_scn076ChildA[i]) || (TRACE_SCN_TID_OF(frames[k].curTask) != aTid)) {
                continue;
            }
            if (frames[k].eventType == TASK_CREATE) {
                hitCreate++;
#if TRACE_SCN_SMP_DUALCORE
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[k], 0), TRUE, k, EXIT); /* 同锁无互踩: A 侧经手帧在核 0 */
#endif
            } else if (frames[k].eventType == TASK_DELETE) {
                hitDelete++;
#if TRACE_SCN_SMP_DUALCORE
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[k], 0), TRUE, k, EXIT);
#endif
            }
        }
        ICUNIT_GOTO_EQUAL(hitCreate, 1, hitCreate, EXIT);
        ICUNIT_GOTO_EQUAL(hitDelete, 1, hitDelete, EXIT);
    }

#if TRACE_SCN_SMP_DUALCORE
    for (i = 0; i < 3; i++) { /* 3: B 侧子任务逐一配对审计 */
        UINT32 hitCreate = 0;
        UINT32 hitDelete = 0;
        for (k = 0; k < frameCnt; k++) {
            if ((TRACE_SCN_TID_OF(frames[k].identity) != g_scn076ChildB[i]) || (TRACE_SCN_TID_OF(frames[k].curTask) != bTid)) {
                continue;
            }
            if (frames[k].eventType == TASK_CREATE) {
                hitCreate++;
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[k], 1), TRUE, k, EXIT); /* B 侧经手帧在核 1 */
            } else if (frames[k].eventType == TASK_DELETE) {
                hitDelete++;
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[k], 1), TRUE, k, EXIT);
            }
        }
        ICUNIT_GOTO_EQUAL(hitCreate, 1, hitCreate, EXIT);
        ICUNIT_GOTO_EQUAL(hitDelete, 1, hitDelete, EXIT);
    }
#endif

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    (VOID)LOS_SemDelete(g_scn076GoSem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace076(VOID)
{
    TEST_ADD_CASE("ItLosTrace076", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
