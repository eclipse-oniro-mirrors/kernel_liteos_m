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
 * @tc.name      ItLosTrace035
 * @tc.desc      互斥锁临界区 PEND→POST 配对不交叉。
 * @tc.coverage scenario: 临界区帧区间互不重叠(锁语义在帧叙事上的投影)+sharedCnt 无丢更新
 */

#define SCN035_ROUNDS 2

static volatile INT32 g_scn035Shared;

static UINT32 Scn035Producer(UINT32 arg)
{
    UINT32 i;
    UINT32 ret;
    UINT32 msg = 0xC1;
    (VOID)arg;
    for (i = 0; i < SCN035_ROUNDS; i++) {
        ret = LOS_MuxPend(g_traceMux, LOS_WAIT_FOREVER);
        if (ret != LOS_OK) {
            return LOS_NOK;
        }
        ret = LOS_QueueWriteCopy(g_traceQueue, &msg, sizeof(UINT32), 0); /* 临界区写 */
        if (ret != LOS_OK) {
            (VOID)LOS_MuxPost(g_traceMux);
            return LOS_NOK;
        }
        g_scn035Shared++;
        LOS_TaskDelay(1); /* 1: 临界区内让出制造真实抢锁交错 */
        ret = LOS_MuxPost(g_traceMux);
        if (ret != LOS_OK) {
            return LOS_NOK;
        }
    }
    g_traceFlag[0] = 1;
    return LOS_SemPost(g_traceSem[0]);
}

static UINT32 Scn035Consumer(UINT32 arg)
{
    UINT32 i;
    UINT32 ret;
    UINT32 buf = 0;
    UINT32 rsize;
    (VOID)arg;
    for (i = 0; i < SCN035_ROUNDS; i++) {
        ret = LOS_MuxPend(g_traceMux, LOS_WAIT_FOREVER);
        if (ret != LOS_OK) {
            return LOS_NOK;
        }
        rsize = sizeof(UINT32);
        ret = LOS_QueueReadCopy(g_traceQueue, &buf, &rsize, 0); /* 临界区读 */
        if (ret != LOS_OK) {
            (VOID)LOS_MuxPost(g_traceMux);
            return LOS_NOK;
        }
        if (buf != 0xC1) { /* 读出值==写入值 */
            (VOID)LOS_MuxPost(g_traceMux);
            return LOS_NOK;
        }
        g_scn035Shared--;
        LOS_TaskDelay(1); /* 1: 临界区内让出制造交错 */
        ret = LOS_MuxPost(g_traceMux);
        if (ret != LOS_OK) {
            return LOS_NOK;
        }
    }
    g_traceFlag[1] = 1;
    return LOS_SemPost(g_traceSem[0]);
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 prodTid = (UINT32)-1;
    UINT32 consTid = (UINT32)-1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 i;
    INT32 pendP[SCN035_ROUNDS], postP[SCN035_ROUNDS]; /* 生产者按 eventCount 序的 PEND/POST 下标 */
    INT32 pendC[SCN035_ROUNDS], postC[SCN035_ROUNDS]; /* 消费者 */
    UINT32 pendPCnt = 0, postPCnt = 0, pendCCnt = 0, postCCnt = 0;

    g_scn035Shared = 0;
    g_traceFlag[0] = 0;
    g_traceFlag[1] = 0;

    ret = LOS_SemCreate(0, &g_traceSem[0]);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 步骤1: 归一(MUX|QUE) */
    ret = TraceScnSessionBegin(TRACE_MUX_FLAG | TRACE_QUE_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxCreate(&g_traceMux);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreate("scn035q", 2, &g_traceQueue, 0, 4); /* 2: len; 4: msgSize */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 两同优先级任务(高于主控) */
    ret = TraceScnTaskCreate("scn035P", (TSK_ENTRY_FUNC)Scn035Producer, (TASK_PRIO_TEST - 2),
                             (TASK_STACK_SIZE_TEST), &prodTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = TraceScnTaskCreate("scn035C", (TSK_ENTRY_FUNC)Scn035Consumer, (TASK_PRIO_TEST - 2),
                             (TASK_STACK_SIZE_TEST), &consTid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 主控等双方完成 */
    ret = LOS_SemPend(g_traceSem[0], 100);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_traceSem[0], 100);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_scn035Shared, 0, g_scn035Shared, EXIT); /* 互斥保护无丢更新 */
    ICUNIT_GOTO_EQUAL(g_traceFlag[0], 1, g_traceFlag[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_traceFlag[1], 1, g_traceFlag[1], EXIT);

    /* 步骤4: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 PEND/POST 各 2K 条 identity==mux, 按 task 二分各 K 条 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_PEND, g_traceMux), 2 * SCN035_ROUNDS,
                      2 * SCN035_ROUNDS, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_POST, g_traceMux), 2 * SCN035_ROUNDS,
                      2 * SCN035_ROUNDS, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == MUX_PEND) && (frames[i].identity == g_traceMux)) {
            if (TRACE_SCN_TID_OF(frames[i].curTask) == prodTid) {
                pendP[pendPCnt] = (INT32)i;
                pendPCnt++;
            } else if (TRACE_SCN_TID_OF(frames[i].curTask) == consTid) {
                pendC[pendCCnt] = (INT32)i;
                pendCCnt++;
            }
        } else if ((frames[i].eventType == MUX_POST) && (frames[i].identity == g_traceMux)) {
            if (TRACE_SCN_TID_OF(frames[i].curTask) == prodTid) {
                postP[postPCnt] = (INT32)i;
                postPCnt++;
            } else if (TRACE_SCN_TID_OF(frames[i].curTask) == consTid) {
                postC[postCCnt] = (INT32)i;
                postCCnt++;
            }
        }
    }
    ICUNIT_GOTO_EQUAL(pendPCnt, SCN035_ROUNDS, pendPCnt, EXIT);
    ICUNIT_GOTO_EQUAL(pendCCnt, SCN035_ROUNDS, pendCCnt, EXIT);
    ICUNIT_GOTO_EQUAL(postPCnt, SCN035_ROUNDS, postPCnt, EXIT);
    ICUNIT_GOTO_EQUAL(postCCnt, SCN035_ROUNDS, postCCnt, EXIT);

    /* 4-2 同任务交替: PEND_i < POST_i < PEND_{i+1}(锁语义强制), POST 帧 ownerId==释放者 */
    for (i = 0; i < SCN035_ROUNDS; i++) {
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[pendP[i]], &frames[postP[i]]), TRUE, i, EXIT);
        ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[pendC[i]], &frames[postC[i]]), TRUE, i, EXIT);
        ICUNIT_GOTO_EQUAL(frames[postP[i]].params[1], prodTid, frames[postP[i]].params[1], EXIT);
        ICUNIT_GOTO_EQUAL(frames[postC[i]].params[1], consTid, frames[postC[i]].params[1], EXIT);
        if (i > 0) {
            ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[postP[i - 1]], &frames[pendP[i]]), TRUE, i, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[postC[i - 1]], &frames[pendC[i]]), TRUE, i, EXIT);
        }
    }

    /* 4-3 临界区帧区间不交叉(锁语义在帧叙事上的投影): 写帧/读帧按 eventCount 序严格交替
     * W,R,W,...——阻塞获取使等待者的 [PEND,POST] 区间嵌套持有者的区间, "区间端点不相交"
     * 不可断言(首版实证); 交替性等价证明读写临界区不交错且轮转配对 */
    {
        UINT32 expectWrite = 1; /* 1: 期望下一条是写帧(生产者先持锁) */
        for (i = 0; i < frameCnt; i++) {
            if ((frames[i].eventType != QUEUE_RW) || (frames[i].identity != g_traceQueue)) {
                continue;
            }
            if (expectWrite == 1) {
                ICUNIT_GOTO_EQUAL(frames[i].params[2], OS_QUEUE_WRITE_TAIL, i, EXIT);
                ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask),
                                  prodTid,
                                  TRACE_SCN_TID_OF(frames[i].curTask),
                                  EXIT);
                expectWrite = 0;
            } else {
                ICUNIT_GOTO_EQUAL(frames[i].params[2], OS_QUEUE_READ_HEAD, i, EXIT);
                ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask),
                                  consTid,
                                  TRACE_SCN_TID_OF(frames[i].curTask),
                                  EXIT);
                expectWrite = 1;
            }
        }
    }

    /* 4-4 临界区内 RW 帧归属: 写帧(op=3)夹在某个生产者 [PEND,POST] 区间且 curTask==prod;
     * 读帧(0)夹在某个消费者区间且 curTask==cons */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType != QUEUE_RW) || (frames[i].identity != g_traceQueue)) {
            continue;
        }
        if (frames[i].params[2] == OS_QUEUE_WRITE_TAIL) {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), prodTid, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
            ICUNIT_GOTO_EQUAL((TraceScnBefore(&frames[pendP[0]], &frames[i]) &&
                               TraceScnBefore(&frames[i], &frames[postP[0]])) ||
                              (TraceScnBefore(&frames[pendP[SCN035_ROUNDS - 1]], &frames[i]) &&
                               TraceScnBefore(&frames[i], &frames[postP[SCN035_ROUNDS - 1]])),
                              TRUE, i, EXIT);
        } else {
            ICUNIT_GOTO_EQUAL(TRACE_SCN_TID_OF(frames[i].curTask), consTid, TRACE_SCN_TID_OF(frames[i].curTask), EXIT);
            ICUNIT_GOTO_EQUAL((TraceScnBefore(&frames[pendC[0]], &frames[i]) &&
                               TraceScnBefore(&frames[i], &frames[postC[0]])) ||
                              (TraceScnBefore(&frames[pendC[SCN035_ROUNDS - 1]], &frames[i]) &&
                               TraceScnBefore(&frames[i], &frames[postC[SCN035_ROUNDS - 1]])),
                              TRUE, i, EXIT);
        }
    }

EXIT:
    (VOID)LOS_TaskDelete(prodTid);
    (VOID)LOS_TaskDelete(consTid);
    (VOID)LOS_QueueDelete(g_traceQueue);
    (VOID)LOS_MuxDelete(g_traceMux);
    (VOID)LOS_SemDelete(g_traceSem[0]);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace035(VOID)
{
    TEST_ADD_CASE("ItLosTrace035", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
