/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided the following conditions are met:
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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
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
 * @tc.name      ItLosTrace034
 * @tc.desc      事件同步通道：EVENT_WRITE→READ 唤醒对账。
 * @tc.coverage scenario: READ 帧(阻塞前)先于 WRITE 帧, 唤醒者事件先于被唤醒者恢复后的帧
 */

/* 用例简要描述: 事件同步通道：EVENT_WRITE→EVENT_READ 作为『有数据可取』通知，帧序列与唤醒对账——READ 帧在阻塞前记录先于 WRITE 帧、WRITE 帧先于消费者恢复后的下一帧，identity=对象指针逐帧相等，参数抽检正确
 * 1) mask=EVENT(0x400); 静态事件 ev;
 * 2) 创建消费者(高优先级): 两轮 {EventRead(OR, FOREVER) 阻塞→唤醒后断言读位清除};
 * 3) 主控 Delay 后 EventWrite(0x1), 等消费者进入第二轮再 EventWrite(0x2);
 * 4) EventClear 后 Stop→遍历: CREATE/READ/WRITE/CLEAR 帧各 1/2/2/1,
 *    identity 全==&ev; 因果链 R1<W1<R2<W2; W 帧参数=[写前值, events]; R 帧=[值,mask,mode];
 * 5) 清理。 */

static EVENT_CB_S g_scn034Event;
static volatile UINT32 g_scn034Round;
static UINT32 g_scn034Done;

static UINT32 Scn034Consumer(UINT32 arg)
{
    UINT32 ret;
    (VOID)arg;
    ret = LOS_EventRead(&g_scn034Event, 0x1, LOS_WAITMODE_OR, LOS_WAIT_FOREVER);
    if (ret != 0x1) { /* 读后匹配位清除(OR 模式), 返回命中事件 */
        return LOS_NOK;
    }
    g_scn034Round = 1; /* 1: 第一轮完成 */
    ret = LOS_EventRead(&g_scn034Event, 0x2, LOS_WAITMODE_OR, LOS_WAIT_FOREVER);
    if (ret != 0x2) { /* 2: 第二轮特征位 */
        return LOS_NOK;
    }
    g_scn034Round = 2; /* 2: 两轮完成 */
    return LOS_SemPost(g_scn034Done);
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 consTid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxR1, idxW1, idxR2, idxW2;
    UINT32 roundCnt = 0;

    (VOID)memset_s(&g_scn034Event, sizeof(EVENT_CB_S), 0, sizeof(EVENT_CB_S));
    g_scn034Round = 0;

    ret = LOS_SemCreate(0, &g_scn034Done);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 步骤1: 归一(EVENT) */
    LOS_TraceEventMaskSet(TRACE_EVENT_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 初始化事件+创建消费者(高优先级先阻塞) */
    ret = LOS_EventInit(&g_scn034Event);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn034Consumer;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 5; /* 5: 消费者高于主控 */
    taskParam.pcName = "scn034C";
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    ret = LOS_TaskCreate(&consTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* 消费者阻塞于第一轮 EventRead(0x1), 主控恢复 */

    /* 步骤3: 两轮通知 */
    ret = LOS_EventWrite(&g_scn034Event, 0x1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    /* 消费者命中第一轮, 置 round=1 后阻塞于第二轮 Read(0x2) */
    while ((g_scn034Round < 1) && (roundCnt < 100000)) { /* 有界等消费者进入第二轮 */
        roundCnt++;
    }
    ICUNIT_GOTO_EQUAL(g_scn034Round, 1, g_scn034Round, EXIT);
    ret = LOS_EventWrite(&g_scn034Event, 0x2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_scn034Done, 50); /* 50: 等消费者完成 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_scn034Round, 2, g_scn034Round, EXIT);

    /* 步骤4: Clear+Stop 后遍历 */
    ret = LOS_EventClear(&g_scn034Event, 0xFFFFFFFF);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 帧计数: CREATE/READ/WRITE/CLEAR 各 1/2/2/1, identity 全==&ev */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CREATE, (UINTPTR)&g_scn034Event), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_READ, (UINTPTR)&g_scn034Event), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_WRITE, (UINTPTR)&g_scn034Event), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CLEAR, (UINTPTR)&g_scn034Event), 1, 1, EXIT);

    /* 4-2 因果链 R1<W1<R2<W2(READ 帧先于 WRITE 帧=阻塞前记录; W2 后消费者恢复) */
    idxR1 = TraceScnIndex(frames, frameCnt, EVENT_READ, (UINTPTR)&g_scn034Event, 0);
    idxW1 = TraceScnIndex(frames, frameCnt, EVENT_WRITE, (UINTPTR)&g_scn034Event, 0);
    idxR2 = TraceScnIndex(frames, frameCnt, EVENT_READ, (UINTPTR)&g_scn034Event, 1);
    idxW2 = TraceScnIndex(frames, frameCnt, EVENT_WRITE, (UINTPTR)&g_scn034Event, 1);
    ICUNIT_GOTO_NOT_EQUAL(idxR1, -1, idxR1, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxW1, -1, idxW1, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxR2, -1, idxR2, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxW2, -1, idxW2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxR1], &frames[idxW1]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxW1], &frames[idxR2]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxR2], &frames[idxW2]), TRUE, 0, EXIT);

    /* 4-3 参数抽检: W 帧params[1]==events(0x1/0x2); R 帧 params[1]==mask */
    ICUNIT_GOTO_EQUAL(frames[idxW1].params[1], 0x1, frames[idxW1].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxW2].params[1], 0x2, frames[idxW2].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxR1].params[1], 0x1, frames[idxR1].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxR2].params[1], 0x2, frames[idxR2].params[1], EXIT);

EXIT:
    (VOID)LOS_TaskDelete(consTid);
    (VOID)LOS_EventDestroy(&g_scn034Event);
    (VOID)LOS_SemDelete(g_scn034Done);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace034(VOID)
{
    TEST_ADD_CASE("ItLosTrace034", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
