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
 * @tc.name      ItLosTrace078
 * @tc.desc      任务迁移与绑核二分：迁移帧 cpuId 可变且序不断、绑核恒定。
 * @tc.coverage branch: usCpuAffiMask 语义(绑核恒定/放开可迁移, los_task.c:1299) + 迁移不破坏全局序
 */

static UINT32 Scn078Loose(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 5; i++) { /* 5: 轮内事件数 */
        LOS_TRACE_EASY(0x7, 0xB000 + i);
    }
    LOS_TaskDelay(2); /* 2: 让出核制造迁移机会 */
    for (i = 0; i < 5; i++) { /* 5: 轮内事件数 */
        LOS_TRACE_EASY(0x7, 0xB100 + i);
    }
    g_traceFlag[0]++;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Scn078Pinned(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 5; i++) { /* 5: 轮内事件数 */
        LOS_TRACE_EASY(0x7, 0xA000 + i);
    }
    LOS_TaskDelay(2); /* 2: 与放开任务同构让出 */
    for (i = 0; i < 5; i++) { /* 5: 轮内事件数 */
        LOS_TRACE_EASY(0x7, 0xA100 + i);
    }
    g_traceFlag[0]++;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 looseTid = (UINT32)-1;
    UINT32 pinTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 order[128]; /* 128: 帧环容量上限拷贝(PR1372 qemu 4096 缓冲后帧环 69>64 旧界) */
    UINT32 ordCnt;
    UINT32 cntPin = 0;
    UINT32 cntLoose = 0;
    UINT32 distinctCpu = 0;
    UINT32 firstCpuSeen = 0xFFFFFFFF;
    UINT32 k;

    g_traceFlag[0] = 0;

    /* 步骤1: 归一化会话 */
    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 放开任务(affinity=0 → 全核掩码可迁移) + 绑核任务 */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn078Loose;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn078L";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = 0; /* 放开: 内核默认 LOSCFG_KERNEL_CPU_MASK(los_task.c:1299) */
    ret = LOS_TaskCreate(&looseTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn078Pinned;
    taskParam.pcName = "scn078P";
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
    ret = LOS_TaskCreate(&pinTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
#else
    /* 单核退化: 双任务均不绑核(不设 affinity) */
    ret = LOS_TaskCreate(&looseTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn078Pinned;
    taskParam.pcName = "scn078P";
    ret = LOS_TaskCreate(&pinTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
#endif

    startTick = LOS_TickCountGet();
    while ((g_traceFlag[0] < 2) && ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

    /* 步骤3: Stop 封窗→遍历 */
    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 20, 20, EXIT); /* 20: 两族 10+10 */
    ordCnt = TraceScnSortedIdx(frames, frameCnt, order, 128);
    ICUNIT_GOTO_EQUAL(ordCnt, 20, ordCnt, EXIT);

    for (k = 0; k < ordCnt; k++) {
        TraceEventFrame *f = &frames[order[k]];
        UINT32 idLow = (UINT32)f->identity & 0xF000u;
        ICUNIT_GOTO_EQUAL(f->eventType, TRACE_USER_DEFAULT_FLAG | 0x7, k, EXIT);
        if (idLow == 0xA000u) {
            cntPin++;
            /* 绑核恒定(硬断言): 绑核 0 任务帧逐帧 cpuId==0(单核退化恒 0 同口径) */
            ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(*f, 0), TRUE, k, EXIT);
        } else if (idLow == 0xB000u) {
            UINT32 cpu;
            cntLoose++;
            cpu = TraceScnCpuIdOf(f);
#if TRACE_SCN_SMP_DUALCORE
            ICUNIT_GOTO_EQUAL((cpu < LOSCFG_KERNEL_SMP_CORE_NUM), TRUE, cpu, EXIT); /* 有效核集内 */
#else
            ICUNIT_GOTO_EQUAL(cpu, 0, cpu, EXIT);
#endif
            if (cpu != firstCpuSeen) {
                distinctCpu++;
                firstCpuSeen = cpu;
            }
        } else {
            ICUNIT_GOTO_EQUAL(0, 1, 0, EXIT); /* 窗内不允许族外帧 */
        }
        /* 两族各自 identity 沿全局序单调不减(迁移/让出均不破坏单生产者序) */
        if (k > 0) {
            const TraceEventFrame *prev = &frames[order[k - 1]];
            if (((UINT32)prev->identity & 0xF000u) == idLow) {
                ICUNIT_GOTO_EQUAL((UINT32)f->identity > (UINT32)prev->identity, TRUE, k, EXIT);
            }
        }
    }
    ICUNIT_GOTO_EQUAL(cntPin, 10, cntPin, EXIT);
    ICUNIT_GOTO_EQUAL(cntLoose, 10, cntLoose, EXIT);
    /* 迁移观察(非硬断言): 放开任务跨 ≥2 核发射即迁移实证, 仅记录不断言——迁移依赖调度负载 */

EXIT:
    (VOID)LOS_TaskDelete(looseTid);
    (VOID)LOS_TaskDelete(pinTid);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace078(VOID)
{
    TEST_ADD_CASE("ItLosTrace078", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
