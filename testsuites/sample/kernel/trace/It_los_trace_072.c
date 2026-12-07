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
 * @tc.name      ItLosTrace072
 * @tc.desc      packer 与双核生产并发：消费唯一性、无重复帧无半包。
 * @tc.coverage branch: OsTraceFlush/OsTracePackFrame(消费) × OsTraceEnqueue(生产) 并发
 */

/* 用例简要描述: packer 与双核生产并发：消费唯一性、无重复帧无半包
 * 1) 归一化会话: MaskSet(SEM)→Stop→Reset→Start;
 * 2) 双核: 绑核 0/1 两任务各两轮灌入 EASY(0x7)(0xA000+i/0xA100+i 与 0xB000+i/0xB100+i, 每轮 10 条),
 *    轮间 TaskDelay(2) 让出核——TracePacker(prio 28) 获调度窗口与生产方并发搬运(生产×消费交错);
 * 3) Stop 封窗→遍历: 帧数恰 40; eventCount 排序后严格 +1 且全窗无重复 eventCount 值
 *    (packer 与双核生产三方并发下消费唯一性——无重复搬运无半包帧);
 *    全帧为注入型(半包帧必破坏帧型断言); 各族 identity 沿全局序单调不减;
 * 4) 单核退化: 单助手两轮 20 条同口径; 通用清理。 */

static volatile UINT32 g_scn072Done;

static UINT32 Scn072FireA(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 10; i++) { /* 10: 轮内事件数 */
        LOS_TRACE_EASY(0x7, 0xA000 + i);
    }
    LOS_TaskDelay(2); /* 2: 让出核, packer 获调度窗口(生产×消费交错) */
    for (i = 0; i < 10; i++) {
        LOS_TRACE_EASY(0x7, 0xA100 + i);
    }
    g_scn072Done++;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

#if TRACE_SCN_SMP_DUALCORE
static UINT32 Scn072FireB(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 10; i++) { /* 10: 轮内事件数 */
        LOS_TRACE_EASY(0x7, 0xB000 + i);
    }
    LOS_TaskDelay(2); /* 2: 让出核, packer 获调度窗口 */
    for (i = 0; i < 10; i++) {
        LOS_TRACE_EASY(0x7, 0xB100 + i);
    }
    g_scn072Done++;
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
    UINT32 order[128]; /* 128: 帧环容量上限拷贝(PR1372 qemu 4096 缓冲后帧环 69>64 旧界) */
    UINT32 ordCnt;
    UINT32 total;
    UINT32 k;
    UINT32 w;

    g_scn072Done = 0;

    /* 步骤1: 归一化会话 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 双核两轮灌入(轮间让出制造生产×消费交错) */
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn072FireB;
    taskParam.pcName = "scn072B";
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
#endif

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn072FireA;
    taskParam.pcName = "scn072A";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&aTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    startTick = LOS_TickCountGet();
    while ((g_scn072Done < ((TRACE_SCN_SMP_DUALCORE != 0) ? 2 : 1)) &&
           ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

    /* 步骤3: Stop 封窗→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    total = (TRACE_SCN_SMP_DUALCORE != 0) ? 40 : 20; /* 40: 双核 2×10+2×10; 单核退化 20 */
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), total, total, EXIT);
    ordCnt = TraceScnSortedIdx(frames, frameCnt, order, 128);
    ICUNIT_GOTO_EQUAL(ordCnt, total, ordCnt, EXIT);

    /* 3-1 消费唯一性: 排序后 eventCount 严格 +1(三方并发下无重复搬运/无半包/无丢失) */
    for (k = 1; k < ordCnt; k++) {
        ICUNIT_GOTO_EQUAL(frames[order[k]].eventCount - frames[order[k - 1]].eventCount, 1, k, EXIT);
    }
    /* 半包帧必破坏帧型断言(严格 +1 已保证帧数与序, 逐帧再验帧型) */
    for (k = 0; k < ordCnt; k++) {
        ICUNIT_GOTO_EQUAL(frames[order[k]].eventType, TRACE_USER_DEFAULT_FLAG | 0x7, k, EXIT);
    }

    /* 3-2 全窗无重复 eventCount 值(两两不等——双重校验消费唯一性) */
    for (k = 0; k < ordCnt; k++) {
        for (w = k + 1; w < ordCnt; w++) {
            ICUNIT_GOTO_NOT_EQUAL(frames[order[k]].eventCount, frames[order[w]].eventCount, k, EXIT);
        }
    }

    /* 3-3 各族 identity 沿全局序单调不减(单生产者序在 packer 交错搬运下保持) */
    for (k = 1; k < ordCnt; k++) {
        const TraceEventFrame *prev = &frames[order[k - 1]];
        const TraceEventFrame *cur = &frames[order[k]];
        if (((UINT32)prev->identity & 0xF000u) == ((UINT32)cur->identity & 0xF000u)) {
            ICUNIT_GOTO_EQUAL((UINT32)cur->identity >= (UINT32)prev->identity, TRUE, k, EXIT);
        }
    }

EXIT:
    (VOID)LOS_TaskDelete(aTid);
    (VOID)LOS_TaskDelete(bTid);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace072(VOID)
{
    TEST_ADD_CASE("ItLosTrace072", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
