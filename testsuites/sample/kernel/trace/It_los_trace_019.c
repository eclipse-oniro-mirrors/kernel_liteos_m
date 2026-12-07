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
 * @tc.name      ItLosTrace019
 * @tc.desc      信号量/互斥锁/事件占用期删除帧行为。
 * @tc.coverage branch: los_sem/los_event 埋点在 OUT 标签后无条件、los_mux 埋点在锁前、EVENT_CREATE NULL 前埋点
 */

/* 用例简要描述: 信号量/互斥锁/事件占用期删除帧行为审计：对象被等待者占用/持有时删除失败仍产删除帧——SEM/EVENT 帧以 ret 参数可识别成败、MUX 以 count/owner 参数可识别（持锁 count!=0），成功后删除帧 ret==LOS_OK/count==0；EVENT 失败创建（NULL）产 identity==0 帧（六族唯一）且 NULL 删除不产帧
 * 1) 预备(归一前): 创建握手信号量(过程帧不进审计窗);
 * 2) 归一(mask=SEM|MUX|EVENT 0x1C00);
 * 3) 信号量段: S1 创建→辅助任务 Pend 挂入等待→SemDelete 失败(PENDED 帧)→Post 唤醒→SemDelete 成功(ret==LOS_OK);
 * 4) 互斥锁段: M1 创建→辅助任务持锁(count!=0)→MuxDelete 失败(持锁帧)→辅助任务 Post 释放→MuxDelete 成功(count==0);
 * 5) 事件段: E1 Init→辅助任务 EventRead 挂入等待→EventDestroy 失败(SHOULD_NOT_DESTROYED 帧)→Write 唤醒→EventDestroy 成功;
 *    另: EventInit(NULL) 产 EVENT_CREATE identity==0 帧, EventDestroy(NULL) 不产帧;
 * 6) Stop→遍历: 三族 CREATE/DELETE 各 1/2(identity 过滤, EVENT 排除 identity==0), 失败帧参数可识别,
 *    使用类帧(SEM_PEND/POST、MUX_PEND/POST、EVENT_READ/WRITE)存在;
 * 7) 清理。 */

static UINT32 g_scn019DoneSem;  /* 握手信号量(归一前创建, 帧不进窗) */
static UINT32 g_scn019HoldSem;
static UINT32 g_scn019AudSem;   /* 被审计对象 S1 */
static UINT32 g_scn019AudMux;   /* 被审计对象 M1 */
static EVENT_CB_S g_scn019AudEvent; /* 被审计对象 E1(静态) */

static UINT32 Scn019SemHelper(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn019AudSem, 100); /* 100: 挂入等待(占用期) */
    (VOID)LOS_SemPost(g_scn019DoneSem);
    LOS_TaskDelay(200); /* 200: 停车, 由清理段删除 */
    return 0;
}

static UINT32 Scn019MuxHelper(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_MuxPend(g_scn019AudMux, LOS_WAIT_FOREVER); /* 获得持锁 */
    (VOID)LOS_SemPend(g_scn019HoldSem, 100); /* 100: 持锁阻塞等待释放指令 */
    (VOID)LOS_MuxPost(g_scn019AudMux); /* 归还 */
    (VOID)LOS_SemPost(g_scn019DoneSem);
    LOS_TaskDelay(200);
    return 0;
}

static UINT32 Scn019EventHelper(UINT32 arg)
{
    (VOID)arg;
    (VOID)LOS_EventRead(&g_scn019AudEvent, 0x1, LOS_WAITMODE_OR, 100); /* 100: 挂入等待 */
    (VOID)LOS_SemPost(g_scn019DoneSem);
    LOS_TaskDelay(200);
    return 0;
}

static UINT32 Scn019SpawnHelper(TSK_ENTRY_FUNC entry, const CHAR *name)
{
    UINT32 tid = (UINT32)-1;
    TSK_INIT_PARAM_S taskParam = {0};

    taskParam.pfnTaskEntry = entry;
    taskParam.usTaskPrio = TASK_PRIO_TEST + 1; /* 26: 低于本任务, delay 让出后运行 */
    taskParam.pcName = (CHAR *)name;
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    if (LOS_TaskCreate(&tid, &taskParam) != LOS_OK) {
        return (UINT32)-1;
    }
    return tid;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 tidA = (UINT32)-1;
    UINT32 tidB = (UINT32)-1;
    UINT32 tidC = (UINT32)-1;
    INT32 idx;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    (VOID)memset_s(&g_scn019AudEvent, sizeof(EVENT_CB_S), 0, sizeof(EVENT_CB_S));

    /* 步骤1: 预备握手信号量(归一前, 其帧不进审计窗) */
    ret = LOS_SemCreate(0, &g_scn019DoneSem);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SemCreate(0, &g_scn019HoldSem);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 步骤2: 归一 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG | TRACE_MUX_FLAG | TRACE_EVENT_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: 信号量段——占用期删除失败帧(ret==PENDED) + 成功帧(ret==LOS_OK) */
    ret = LOS_SemCreate(0, &g_scn019AudSem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    tidA = Scn019SpawnHelper((TSK_ENTRY_FUNC)Scn019SemHelper, "scn019s");
    ICUNIT_GOTO_NOT_EQUAL(tidA, (UINT32)-1, tidA, EXIT);
    LOS_TaskDelay(1); /* 1: 让辅助任务运行挂入等待 */
    ret = LOS_SemDelete(g_scn019AudSem);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_SEM_PENDED, ret, EXIT); /* 有等待者删除失败 */
    ret = LOS_SemPost(g_scn019AudSem); /* 唤醒等待者 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_scn019DoneSem, 50); /* 50: 等辅助任务退出临界区 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemDelete(g_scn019AudSem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 互斥锁段——持锁删除失败帧(count!=0) + 成功帧(count==0) */
    ret = LOS_MuxCreate(&g_scn019AudMux);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    tidB = Scn019SpawnHelper((TSK_ENTRY_FUNC)Scn019MuxHelper, "scn019m");
    ICUNIT_GOTO_NOT_EQUAL(tidB, (UINT32)-1, tidB, EXIT);
    LOS_TaskDelay(1); /* 1: 让辅助任务获锁并持锁阻塞 */
    ret = LOS_MuxDelete(g_scn019AudMux);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT); /* 持锁删除失败 */
    ret = LOS_SemPost(g_scn019HoldSem); /* 指令释放 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_scn019DoneSem, 50);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete(g_scn019AudMux);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤5: 事件段——有等待者销毁失败帧(ret==SHOULD_NOT_DESTROYED) + 成功帧;
     * EventInit(NULL) 产 identity==0 的 EVENT_CREATE 帧(埋点在 NULL 检查前, 六族唯一); Destroy(NULL) 不产帧 */
    ret = LOS_EventInit(&g_scn019AudEvent);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    tidC = Scn019SpawnHelper((TSK_ENTRY_FUNC)Scn019EventHelper, "scn019e");
    ICUNIT_GOTO_NOT_EQUAL(tidC, (UINT32)-1, tidC, EXIT);
    LOS_TaskDelay(1); /* 1: 让辅助任务挂入事件等待 */
    ret = LOS_EventDestroy(&g_scn019AudEvent);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_EVENT_SHOULD_NOT_DESTROYED, ret, EXIT);
    ret = LOS_EventWrite(&g_scn019AudEvent, 0x1); /* 唤醒等待者 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(g_scn019DoneSem, 50);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventInit(NULL);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT); /* NULL 失败创建(产 identity==0 帧) */
    ret = LOS_EventDestroy(NULL);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT); /* NULL 删除不产帧 */
    ret = LOS_EventDestroy(&g_scn019AudEvent);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤6: Stop 后遍历(按 identity 过滤审计) */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 6-1 三族 CREATE 各 1(EVENT 排除 identity==0 的失败创建帧) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, g_scn019AudSem), 1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_CREATE, g_scn019AudMux), 1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CREATE, (UINTPTR)&g_scn019AudEvent), 1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CREATE, (UINTPTR)NULL), 1, 0, EXIT); /* NULL 帧恰 1 */

    /* 6-2 SEM_DELETE(S1) 2 帧: 失败 ret==PENDED + 成功 ret==LOS_OK */
    idx = TraceScnIndex(frames, frameCnt, SEM_DELETE, g_scn019AudSem, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_ERRNO_SEM_PENDED, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, SEM_DELETE, g_scn019AudSem, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);

    /* 6-3 MUX_DELETE(M1) 2 帧: 失败 count!=0(持锁) + 成功 count==0 */
    idx = TraceScnIndex(frames, frameCnt, MUX_DELETE, g_scn019AudMux, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(frames[idx].params[1], 0, frames[idx].params[1], EXIT);
    idx = TraceScnIndex(frames, frameCnt, MUX_DELETE, g_scn019AudMux, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[1], 0, frames[idx].params[1], EXIT);

    /* 6-4 EVENT_DELETE(E1) 2 帧: 失败 ret==SHOULD_NOT_DESTROYED + 成功 ret==LOS_OK;
     * EVENT_DELETE identity==0 不存在(Destroy(NULL) 无帧) */
    idx = TraceScnIndex(frames, frameCnt, EVENT_DELETE, (UINTPTR)&g_scn019AudEvent, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_ERRNO_EVENT_SHOULD_NOT_DESTROYED, frames[idx].params[0], EXIT);
    idx = TraceScnIndex(frames, frameCnt, EVENT_DELETE, (UINTPTR)&g_scn019AudEvent, 1);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].params[0], LOS_OK, frames[idx].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_DELETE, (UINTPTR)NULL), 0, 0, EXIT);

    /* 6-5 配对: 有效 CREATE==有效 DELETE==1(SEM ret 口径/EVENT ret 口径/MUX count==0 口径) */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == SEM_DELETE) && (frames[i].identity == g_scn019AudSem) &&
            (frames[i].params[0] == LOS_OK)) {
            break;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(i, frameCnt, i, EXIT);

    /* 6-6 使用类帧存在(identity 过滤) */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SEM_PEND, g_scn019AudSem, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SEM_POST, g_scn019AudSem, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_PEND, g_scn019AudMux, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, MUX_POST, g_scn019AudMux, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, EVENT_READ, (UINTPTR)&g_scn019AudEvent, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, EVENT_WRITE, (UINTPTR)&g_scn019AudEvent, 0), -1, 0, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(tidA);
    (VOID)LOS_TaskDelete(tidB);
    (VOID)LOS_TaskDelete(tidC);
    (VOID)LOS_SemDelete(g_scn019AudSem);
    (VOID)LOS_MuxDelete(g_scn019AudMux);
    (VOID)LOS_EventDestroy(&g_scn019AudEvent);
    (VOID)LOS_SemDelete(g_scn019DoneSem);
    (VOID)LOS_SemDelete(g_scn019HoldSem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace019(VOID)
{
    TEST_ADD_CASE("ItLosTrace019", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
