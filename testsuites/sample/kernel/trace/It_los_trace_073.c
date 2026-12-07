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
 * @tc.name      ItLosTrace073
 * @tc.desc      跨核并发 stop：volatile 状态可见性、stop 后全局流静默。
 * @tc.coverage branch: LOS_TraceStop 失能先行+锁外 flush(los_trace.c:433-448) + g_enableTrace volatile
 */

/* 用例简要描述: 跨核并发 stop：volatile 状态可见性、stop 后全局流静默
 * 1) 归一化会话: MaskSet(SEM)→Stop→Reset→Start(窗口纯 EASY 注入);
 * 2) 建负载任务(双核绑核 1): 无让出灌 30 条 EASY(0x7)(0xD000+i)后停车;
 * 3) 本任务创建负载任务后立即 LOS_TraceStop()——与对端核灌入并发(创建序停止竞态, 断言与竞态结果解耦);
 * 4) Stop 后本任务发 EASY 停止后标记(0xDFFF)——失能后发射路径应静默; 二次遍历窗口稳定;
 * 5) Stop 封窗→遍历: 窗内全帧∈[0xD000,0xD01E) 且无 0xDFFF(停止全局生效);
 *    已入窗帧 eventCount 排序后严格 +1(失能与 flush 竞态不产生数据损坏);
 * 6) 单核退化: 负载任务(24)创建即抢占本任务, 30 条先完整入窗后 Stop(单核确定性, count==30);
 * 7) 通用清理。 */

static volatile UINT32 g_scn073LoadDone;

static UINT32 Scn073Load(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 30; i++) { /* 30: 负载事件数 */
        LOS_TRACE_EASY(0x7, 0xD000 + i);
    }
    g_scn073LoadDone = 1;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loadTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 order[128]; /* 128: 帧环容量上限拷贝(PR1372 qemu 4096 缓冲后帧环 69>64 旧界) */
    UINT32 ordCnt;
    UINT32 cntBefore;
    UINT32 k;

    g_scn073LoadDone = 0;

    /* 步骤1: 归一化会话 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2+3: 创建负载任务后立即并发 Stop(SMP 下与对端核灌入竞态; 单核下抢占序先灌完) */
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

    /* 步骤4: Stop 后发射停止后标记(0xDFFF)——失能后发射路径静默且全局生效 */
    LOS_TRACE_EASY(0x7, 0xDFFF);

    /* 有界等负载完成 */
    startTick = LOS_TickCountGet();
    while ((g_scn073LoadDone < 1) && ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    cntBefore = TraceScnCountValid(frames, frameCnt);

    /* 窗口稳定(封窗后只读, 两次读取帧数一致) */
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), cntBefore, cntBefore, EXIT);

    /* 步骤5: 窗内帧合法性——全帧∈负载区间且无停止后标记(停止全局生效) */
    ordCnt = TraceScnSortedIdx(frames, frameCnt, order, 128);
    ICUNIT_GOTO_EQUAL(ordCnt, cntBefore, ordCnt, EXIT);
    for (k = 0; k < ordCnt; k++) {
        ICUNIT_GOTO_EQUAL(frames[order[k]].eventType, TRACE_USER_DEFAULT_FLAG | 0x7, k, EXIT);
        ICUNIT_GOTO_EQUAL(frames[order[k]].identity != 0xDFFF, TRUE, k, EXIT); /* 停止后标记被静默 */
        ICUNIT_GOTO_EQUAL(((UINT32)frames[order[k]].identity >= 0xD000) &&
                          ((UINT32)frames[order[k]].identity < 0xD01E), TRUE, k, EXIT);
    }
#if TRACE_SCN_SMP_DUALCORE
    /* SMP: 停止竞态下入窗帧数不定(0..30 均可能), 仅断言上限(序与完整性按成功帧口径) */
    ICUNIT_GOTO_EQUAL((cntBefore <= 30), TRUE, cntBefore, EXIT);
#else
    /* 单核: 负载任务(24)创建即抢占本任务先灌完 30 条, 30 条全入窗(确定性) */
    ICUNIT_GOTO_EQUAL(cntBefore, 30, cntBefore, EXIT);
#endif
    /* 已入窗帧 eventCount 严格 +1(失能+flush 竞态不产生数据损坏) */
    for (k = 1; k < ordCnt; k++) {
        ICUNIT_GOTO_EQUAL(frames[order[k]].eventCount - frames[order[k - 1]].eventCount, 1, k, EXIT);
    }

EXIT:
    (VOID)LOS_TaskDelete(loadTid);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace073(VOID)
{
    TEST_ADD_CASE("ItLosTrace073", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
