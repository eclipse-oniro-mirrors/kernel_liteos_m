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

#if (LOSCFG_KERNEL_SMP == 1)
#include "los_mp_pri.h" /* LOS_MP_IPI_SCHEDULE: SMP 附加过滤名单成员(los_trace.c:93-94) */
#endif

/*
 * @tc.name      ItLosTrace066
 * @tc.desc      SMP 噪声过滤集：每核 tick 与调度 IPI 零响应帧、信噪分离。
 * @tc.coverage branch: OsTraceHwiFilter(LOS_MP_IPI_SCHEDULE/OS_TICK_INT_NUM 过滤项)
 */

/* 用例简要描述: SMP 噪声过滤集：每核 tick 与调度 IPI 零响应帧、信噪分离（BUG_26 修复联动）
 * 1) 归一化会话: MaskSet(HWI)→Stop→Reset→Start;
 * 2) 信号面: 注册+使能+软触发测试中断 2 次(信噪分离的信——未过滤中断正常入帧);
 * 3) 噪声面(SMP): 唤醒绑核对端任务 2 轮制造调度 IPI 流(每轮跨核唤醒一任务);
 * 4) Stop 封窗→遍历: 测试中断 IN/OUT 帧各恰 2(信号在); SMP 下 IPI 向量
 *    (LOS_MP_IPI_WAKEUP/SCHEDULE)的响应帧恰 0 条(调度 IPI 被默认名单滤除);
 *    BUG_26 修复置 1 后追加断言每核 tick 向量零响应帧;
 * 5) 单核退化: 仅信号面断言(非 SMP 无 IPI 过滤编译); 通用清理。 */

static VOID Scn066HwiHandler(VOID *parm)
{
    (VOID)parm;
}

#if TRACE_SCN_SMP_DUALCORE
static volatile UINT32 g_scn066WakeupCnt;

static UINT32 Scn066WakeupTask(UINT32 arg)
{
    (VOID)arg;
    g_scn066WakeupCnt++;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}
#endif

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

    /* 步骤1: 归一化(HWI) */
    LOS_TraceEventMaskSet(TRACE_HWI_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 信号面——注册+使能+软触发测试中断 2 次 */
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn066HwiHandler, NULL); /* 2: 中断优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (k = 0; k < 2; k++) { /* 2: 触发次数 */
        LOS_HwiTrigger(HWI_NUM_TEST);
        LOS_TaskDelay(1); /* 1: 间隔保逐次入 ISR */
    }
    (VOID)TestHwiDelete(HWI_NUM_TEST);

#if TRACE_SCN_SMP_DUALCORE
    /* 步骤3: 噪声面——2 轮跨核唤醒制造调度 IPI 流(每轮新建绑核对端任务并立即删除重建) */
    for (k = 0; k < 2; k++) { /* 2: IPI 轮数 */
        g_scn066WakeupCnt = 0;
        taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn066WakeupTask;
        taskParam.usTaskPrio = TASK_PRIO_TEST - 1; /* 24: 高优先级保证唤醒后必然抢占调度 */
        taskParam.pcName = "scn066W";
        taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
        taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
        taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1); /* 绑核对端核, 唤醒必发 IPI */
        ret = LOS_TaskCreate(&wakeTid, &taskParam);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        startTick = LOS_TickCountGet();
        while ((g_scn066WakeupCnt < 1) && ((LOS_TickCountGet() - startTick) < 20)) { /* 20: tick 上界 */
        }
        (VOID)LOS_TaskDelete(wakeTid);
        LOS_TaskDelay(1); /* 1: 轮间隔 */
    }
#endif

    /* 步骤4: Stop 封窗→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 信号在: 测试中断 IN/OUT 各恰 2(未过滤中断正常入帧, 信噪分离的信) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, vecA), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, vecA), 2, 2, EXIT);

    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == HWI_RESPONSE_IN) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(frames[i], 1), TRUE, i, EXIT);
        }
    }

#if TRACE_SCN_SMP_DUALCORE
    /* 4-2 噪声不在: 调度/唤醒 IPI 向量的响应帧恰 0 条(SMP 附加过滤名单生效, los_trace.c:93-94) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, LOS_MP_IPI_SCHEDULE), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, LOS_MP_IPI_SCHEDULE), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, LOS_MP_IPI_WAKEUP), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, LOS_MP_IPI_WAKEUP), 0, 0, EXIT);
#endif

#if defined(KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE) && \
    (KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE == 1)
    /* 4-3 BUG_26 修复联动: 每核 tick 向量零响应帧(修复前置隔离期间本断言不编译, 172/173/175 同源) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, TRACE_SCN_TICK_VEC), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, TRACE_SCN_TICK_VEC), 0, 0, EXIT);
#endif

EXIT:
    (VOID)TestHwiDelete(HWI_NUM_TEST);
#if TRACE_SCN_SMP_DUALCORE
    (VOID)LOS_TaskDelete(wakeTid);
#endif
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace066(VOID)
{
    TEST_ADD_CASE("ItLosTrace066", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
