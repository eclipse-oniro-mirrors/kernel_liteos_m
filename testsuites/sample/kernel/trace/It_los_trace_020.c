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
 * @tc.name      ItLosTrace020
 * @tc.desc      失败删除假帧全景与越界无帧。
 * @tc.coverage branch: 五族守卫在帧前提前 return 对比 + 失败帧行为分族核实
 */

static VOID Scn020SwtmrHandler(UINTPTR arg)
{
    (VOID)arg;
}

static UINT32 Scn020TaskT1(UINT32 arg)
{
    (VOID)arg;
    LOS_TaskDelay(1000); /* 1000: 入口长 delay(本用例中永不运行, T1 就绪驻留由他删) */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 t1Tid = (UINT32)-1;
    UINT32 swtmrId = (UINT32)-1;
    UINT32 semId = (UINT32)-1;
    UINT32 muxId = (UINT32)-1;
    UINT32 queueId = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    /* 步骤1: 归一 */
    ret = TraceScnSessionBegin(TRACE_TASK_FLAG | TRACE_SWTMR_FLAG | TRACE_SEM_FLAG | TRACE_MUX_FLAG | TRACE_QUE_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 创建 5 对象(T1 低优先级不抢占, 就绪驻留) */
    ret = TraceScnTaskCreate("scn020T1", (TSK_ENTRY_FUNC)Scn020TaskT1, (TASK_PRIO_TEST + 1),
                             (TASK_STACK_SIZE_TEST), &t1Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SWTMR_CREATE(1000, LOS_SWTMR_MODE_PERIOD, Scn020SwtmrHandler, &swtmrId, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &semId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxCreate(&muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn020q", 2, &queueId, 0, 4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 越界删除五连(守卫在帧前提前 return, 全 0 帧) */
    /* TASK 族首个越界 id 是 g_taskMaxNum(= KERNEL_TSK_LIMIT = LOSCFG_BASE_CORE_TSK_LIMIT+1):
     * +1 槽为 idle 容量预留, 故 LOSCFG_BASE_CORE_TSK_LIMIT 本身落在有效 id 域内, 概率被
     * 活任务占用(真删返回 LOS_OK 且误杀活任务), 不可作越界输入; 边界口径同 It_los_hpl_044.c */
    ret = LOS_TaskDelete(g_taskMaxNum);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrDelete(0xFFFFFFFF); /* 越界 id: >= OS_SWTMR_MAX_TIMERID 守卫在帧前 */
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete((UINT32)LOSCFG_BASE_IPC_SEM_LIMIT);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete((UINT32)LOSCFG_BASE_IPC_MUX_LIMIT);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete((UINT32)LOSCFG_BASE_IPC_QUEUE_LIMIT);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 正常删除 5 对象(T1 他删) */
    ret = LOS_TaskDelete(t1Tid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(semId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete(muxId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤5: 重复删除五连(同 id 再删, 均报错) */
    ret = LOS_TaskDelete(t1Tid);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT); /* SYS_RES_CHECK id 轮换→校验在埋点前早退 */
    ret = LOS_SemDelete(semId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete(muxId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(queueId);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤6: Stop 后遍历审计 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 6-1 TASK 族严格配对: CREATE==DELETE==1, 重复删除 0 假帧(埋点在守卫后) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_CREATE, t1Tid), 1, t1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_DELETE, t1Tid), 1, t1Tid, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, TASK_DELETE, TRACE_SCN_ID_ANY), 1, 1, EXIT);

    /* 6-2 成功删除: SWTMR_DELETE 帧按入参 id 对账(PR1372 埋点改函数入参, 与 CREATE/START/STOP
     * 同轴; 原轮换口径见批次问题记录 20261126_0002, 已随上游修复回改) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, swtmrId), 1,
                      swtmrId, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_DELETE, semId), 2, semId, EXIT); /* 1 成功+1 重复失败 */

    /* 6-3 越界删除全 0: TASK/SEM 总 DELETE 不含越界帧(严格配对/恰 2 已断言);
     * SWTMR/QUEUE/MUX 总帧数恰等于成功+重复(无越界帧) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, TRACE_SCN_ID_ANY), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_DELETE, TRACE_SCN_ID_ANY), 2, 2, EXIT);

    /* 6-4 重复删除分族: TASK/SWTMR 重复删除 0 新增帧(守卫/id 轮换早退), SEM/MUX/QUEUE 各 1 失败帧
     * [PR1372 修复回改] SWTMR_DELETE 帧身份已为入参 id(与 CREATE 同轴)——成功删除的 1 条
     * 也落在 swtmrId 上(原轮换口径下落在轮换后 id, 此处曾为 0), 重复删除零新增=总数仍 1 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SWTMR_DELETE, swtmrId), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_DELETE, semId), 2, semId, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_DELETE, muxId), 2, muxId, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_DELETE, queueId), 2, queueId, EXIT);

    /* 6-5 失败帧识别性: SEM ret!=LOS_OK; MUX/QUEUE state==LOS_UNUSED(0) 可识别;
     * SWTMR 帧仅 timerId 无失败标记(已知语义, 本旅程不对其发起失败删除) */
    idx = TraceScnIndex(frames, frameCnt, SEM_DELETE, semId, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MUX_DELETE, muxId, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_UNUSED, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, QUEUE_DELETE, queueId, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_UNUSED, frames[idx].params[0], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(t1Tid);
    (VOID)LOS_SwtmrDelete(swtmrId);
    (VOID)LOS_SemDelete(semId);
    (VOID)LOS_MuxDelete(muxId);
    (VOID)LOS_QueueDelete(queueId);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace020(VOID)
{
    TEST_ADD_CASE("ItLosTrace020", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
