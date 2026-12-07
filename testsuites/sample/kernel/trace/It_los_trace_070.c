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
 * @tc.name      ItLosTrace070
 * @tc.desc      双核并发入环帧完整性：无撕裂、无串扰、成功帧序连续。
 * @tc.coverage branch: OsTraceEnqueue 锁内写 lite 环(los_trace.c:110-160) 并发安全
 */

/* 用例简要描述: 双核并发入环帧完整性：无撕裂、无串扰、成功帧序连续
 * 1) 归一化会话: MaskSet(SEM)→Stop→Reset→Start;
 * 2) 双核: 绑核 0/1 两任务并发各灌 20 条带自描述载荷的 EASY(0x7)——族 A identity=0xA000+i 且
 *    params[0]=0x5A5A0000|i、族 B identity=0xB000+i 且 params[0]=0x5B5B0000|i(20+20<=lite 环容量无丢弃);
 * 3) Stop 封窗→遍历: 帧数恰 40 且全为注入型; 逐帧载荷自洽(identity 低 16 位==params[0] 低 16 位、
 *    族标签位匹配)——撕裂帧/跨核串扰帧必然破坏配对; eventCount 排序后严格 +1(成功帧序连续);
 *    各族 identity 沿全局序严格递增(单生产者序保持); 族 A 帧 cpuId==0、族 B 帧 cpuId==1;
 *    族计数恰 20/20(吸收原 ItLosTrace205（旧编号）分核计数断言);
 * 4) 单核退化: 单助手 20 条同口径(载荷自洽+序连续), 全帧 cpuId==0, 族计数 20/0(旧编号 205 单核退化口径);
 * 5) 通用清理。
 * 20261130 场景包含归并: 原 ItLosTrace208（旧编号）(双核并发入环, 断言为本例子集)与原 ItLosTrace205（旧编号）
 * (per-core 时间线双视图一致性)经包含分析确认负载与断言均被本例覆盖(205 独有的分核计数
 * 断言以族计数形式并入 3-2), 两用例裁撤归档于批次目录 去重合并归档/。 */

static volatile UINT32 g_scn070Done;

static UINT32 Scn070FireA(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 20; i++) { /* 20: 每核事件数 */
        LOS_TRACE_EASY(0x7, 0xA000 + i, 0x5A5A0000u | i);
    }
    g_scn070Done++;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

#if TRACE_SCN_SMP_DUALCORE
static UINT32 Scn070FireB(UINT32 arg)
{
    UINT32 i;
    (VOID)arg;
    for (i = 0; i < 20; i++) { /* 20: 每核事件数 */
        LOS_TRACE_EASY(0x7, 0xB000 + i, 0x5B5B0000u | i);
    }
    g_scn070Done++;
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

    g_scn070Done = 0;

    /* 步骤1: 归一化会话 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 先建对端核任务再建本核侧任务(双窗并发) */
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn070FireB;
    taskParam.pcName = "scn070B";
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
    ret = LOS_TaskCreate(&bTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
#endif

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn070FireA;
    taskParam.pcName = "scn070A";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&aTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    startTick = LOS_TickCountGet();
    while ((g_scn070Done < ((TRACE_SCN_SMP_DUALCORE != 0) ? 2 : 1)) &&
           ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

    /* 步骤3: Stop 封窗→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    total = (TRACE_SCN_SMP_DUALCORE != 0) ? 40 : 20; /* 40: 双核 20+20; 单核退化 20 */
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), total, total, EXIT);
    ordCnt = TraceScnSortedIdx(frames, frameCnt, order, 128);
    ICUNIT_GOTO_EQUAL(ordCnt, total, ordCnt, EXIT);

    /* 3-1 成功帧序连续: eventCount 排序后严格 +1 */
    for (k = 1; k < ordCnt; k++) {
        ICUNIT_GOTO_EQUAL(frames[order[k]].eventCount - frames[order[k - 1]].eventCount, 1, k, EXIT);
    }

    /* 3-2 逐帧载荷自洽(无撕裂无串扰): identity 族内偏移(低 16 位-族基址)==params[0] 低 16 位
     *     且族标签位匹配; 撕裂帧(params 半新半旧)/串扰帧(跨核参数互写)必然破坏配对 */
    {
        UINT32 cntA = 0;
        UINT32 cntB = 0;
        for (k = 0; k < ordCnt; k++) {
            TraceEventFrame *f = &frames[order[k]];
            UINT32 idLow = (UINT32)f->identity & 0xFFFFu;
            UINT32 pLow = (UINT32)f->params[0] & 0xFFFFu;
            UINT32 pTag = (UINT32)f->params[0] & 0xFFFF0000u;
            ICUNIT_GOTO_EQUAL(f->eventType, TRACE_USER_DEFAULT_FLAG | 0x7, k, EXIT);
            if (idLow >= 0xA000u && idLow <= 0xA01Fu) {
                cntA++;
                ICUNIT_GOTO_EQUAL((idLow - 0xA000u), pLow, k, EXIT);
                ICUNIT_GOTO_EQUAL(pTag, 0x5A5A0000u, k, EXIT);
#if TRACE_SCN_SMP_DUALCORE
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(*f, 0), TRUE, k, EXIT);
#endif
            } else if (idLow >= 0xB000u && idLow <= 0xB01Fu) {
                cntB++;
                ICUNIT_GOTO_EQUAL((idLow - 0xB000u), pLow, k, EXIT);
                ICUNIT_GOTO_EQUAL(pTag, 0x5B5B0000u, k, EXIT);
#if TRACE_SCN_SMP_DUALCORE
                ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(*f, 1), TRUE, k, EXIT);
#endif
            } else {
                ICUNIT_GOTO_EQUAL(0, 1, 0, EXIT); /* 窗内不允许载荷族外帧 */
            }
        }
        /* 族计数恰(吸收原 ItLosTrace205（旧编号）分核计数口径: 双核 20/20, 单核退化 20/0) */
        ICUNIT_GOTO_EQUAL(cntA, 20, cntA, EXIT);
#if TRACE_SCN_SMP_DUALCORE
        ICUNIT_GOTO_EQUAL(cntB, 20, cntB, EXIT);
#else
        ICUNIT_GOTO_EQUAL(cntB, 0, cntB, EXIT);
#endif
    }

    /* 3-3 单生产者序保持: 各族 identity 沿全局序严格递增 */
    for (k = 1; k < ordCnt; k++) {
        const TraceEventFrame *prev = &frames[order[k - 1]];
        const TraceEventFrame *cur = &frames[order[k]];
        if (((UINT32)prev->identity & 0xF000u) == ((UINT32)cur->identity & 0xF000u)) {
            ICUNIT_GOTO_EQUAL((UINT32)cur->identity > (UINT32)prev->identity, TRUE, k, EXIT);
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

VOID ItLosTrace070(VOID)
{
    TEST_ADD_CASE("ItLosTrace070", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
