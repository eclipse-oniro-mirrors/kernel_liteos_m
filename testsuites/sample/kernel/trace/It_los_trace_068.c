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
 * @tc.name      ItLosTrace068
 * @tc.desc      跨核互斥锁临界区不交叉与持有者配对。
 * @tc.coverage branch: MUX_PEND/POST 埋点(count/owner 参数) + 跨核阻塞链因果序
 */

/* 用例简要描述: 跨核互斥锁临界区不交叉与持有者配对（跨核阻塞链）
 * 1) 归一化会话: MaskSet(MUX)→Stop→Reset→Start; 建互斥锁与 go/go2/go3 三信号量;
 * 2) 建持锁者(双核绑核 0): pend(go)→MuxPend 即得→发 EASY 临界区标记(0xA001)并置临界区完成标志→
 *    pend(go3)→MuxPost 释放;
 * 3) 本任务有界等临界区完成标志→建等待者(双核绑核 1): pend(go2)→MuxPend 阻塞于已持锁→
 *    获得后发 EASY 获得标记(0xB001)→MuxPost;
 * 4) 本任务等等待者入阻塞(让 1 tick)→post(go3) 释放锁→有界等双角色完成;
 * 5) Stop 封窗→遍历: 等待者 PEND 帧 params[0]==1(持锁计数)/params[1]==持锁者 tid(跨核持有者证据)、
 *    双 POST 帧 params[0]==1 且 params[1]==释放者 tid(释放前快照——埋点在 LOS_MuxPost 入口);
 *    eventCount 序: 持锁者 PEND<临界区标记<等待者 PEND<持锁者 POST<获得标记<等待者 POST
 *    (临界区帧区间不交叉——等待者获得标记严格后于持锁者 POST);
 * 6) 单核退化: 双角色不绑核同序; 通用清理。 */

static UINT32 g_scn068Mux;
static UINT32 g_scn068GoSem;
static UINT32 g_scn068Go2Sem;
static UINT32 g_scn068Go3Sem;
static volatile UINT32 g_scn068CritDone;
static volatile UINT32 g_scn068HolderDone;
static volatile UINT32 g_scn068WaiterDone;

static UINT32 Scn068Holder(UINT32 arg)
{
    UINT32 ret;
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn068GoSem, 100); /* 100: 有界等待启动指令 */
    ret = LOS_MuxPend(g_scn068Mux, 100); /* 100: 有界等待 */
    if (ret == LOS_OK) {
        LOS_TRACE_EASY(0x7, 0xA001); /* 临界区标记 */
        g_scn068CritDone = 1;
        (VOID)LOS_SemPend(g_scn068Go3Sem, 100); /* 100: 有界等待释放指令 */
        (VOID)LOS_MuxPost(g_scn068Mux);
    }
    g_scn068HolderDone = 1;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Scn068Waiter(UINT32 arg)
{
    UINT32 ret;
    (VOID)arg;
    (VOID)LOS_SemPend(g_scn068Go2Sem, 100); /* 100: 有界等待启动指令 */
    ret = LOS_MuxPend(g_scn068Mux, 100); /* 100: 有界等待(阻塞于已持锁) */
    if (ret == LOS_OK) {
        LOS_TRACE_EASY(0x7, 0xB001); /* 获得标记 */
        (VOID)LOS_MuxPost(g_scn068Mux);
    }
    g_scn068WaiterDone = 1;
    LOS_TaskDelay(100); /* 100: 停车 */
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 holderTid = (UINT32)-1;
    UINT32 waiterTid = (UINT32)-1;
    UINT64 startTick;
    TSK_INIT_PARAM_S taskParam = {0};
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idxPendH = -1;
    INT32 idxPendW = -1;
    INT32 idxPostH = -1;
    INT32 idxPostW = -1;
    INT32 idxCrit;
    INT32 idxGot;
    UINT32 i;

    g_scn068CritDone = 0;
    g_scn068HolderDone = 0;
    g_scn068WaiterDone = 0;

    /* 步骤1: 归一化会话 + 互斥锁 + 信号量 */
    LOS_TraceEventMaskSet(TRACE_MUX_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxCreate(&g_scn068Mux);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_scn068GoSem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_scn068Go2Sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(0, &g_scn068Go3Sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 持锁者 */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn068Holder;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1;
    taskParam.pcName = "scn068H";
    taskParam.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(0);
#endif
    ret = LOS_TaskCreate(&holderTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_SemPost(g_scn068GoSem);

    /* 有界等临界区完成(持锁者在临界区内持锁等待释放指令) */
    startTick = LOS_TickCountGet();
    while ((g_scn068CritDone < 1) && ((LOS_TickCountGet() - startTick) < 20)) { /* 20: tick 上界 */
    }

    /* 步骤3: 等待者(此时 MuxPend 必然阻塞于已持锁) */
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)Scn068Waiter;
    taskParam.pcName = "scn068W";
#if TRACE_SCN_SMP_DUALCORE
    taskParam.usCpuAffiMask = TRACE_SCN_AFFI(1);
#endif
    ret = LOS_TaskCreate(&waiterTid, &taskParam);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)LOS_SemPost(g_scn068Go2Sem);

    /* 步骤4: 让 1 tick 确保等待者已入 PEND 阻塞, 再释放锁(时序容差, C3) */
    LOS_TaskDelay(1);
    (VOID)LOS_SemPost(g_scn068Go3Sem);

    startTick = LOS_TickCountGet();
    while (((g_scn068HolderDone < 1) || (g_scn068WaiterDone < 1)) &&
           ((LOS_TickCountGet() - startTick) < 50)) { /* 50: tick 上界 */
    }

    /* 步骤5: Stop 封窗→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 互斥锁四帧定位(区别于 go/go2 信号量帧: 按 identity==mux 过滤) */
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].identity != g_scn068Mux) {
            continue;
        }
        if ((frames[i].eventType == MUX_PEND) && (TRACE_SCN_TID_OF(frames[i].curTask) == holderTid)) {
            idxPendH = (INT32)i;
        } else if ((frames[i].eventType == MUX_PEND) && (TRACE_SCN_TID_OF(frames[i].curTask) == waiterTid)) {
            idxPendW = (INT32)i;
        } else if ((frames[i].eventType == MUX_POST) && (TRACE_SCN_TID_OF(frames[i].curTask) == holderTid)) {
            idxPostH = (INT32)i;
        } else if ((frames[i].eventType == MUX_POST) && (TRACE_SCN_TID_OF(frames[i].curTask) == waiterTid)) {
            idxPostW = (INT32)i;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(idxPendH, -1, idxPendH, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxPendW, -1, idxPendW, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxPostH, -1, idxPostH, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(idxPostW, -1, idxPostW, EXIT);

    idxCrit = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0xA001, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxCrit, -1, idxCrit, EXIT);
    idxGot = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0xB001, 0);
    ICUNIT_GOTO_NOT_EQUAL(idxGot, -1, idxGot, EXIT);

    /* 5-1 跨核持有者证据: 等待者 PEND 帧计数==1 且 owner==持锁者 tid;
     * 持锁者 PEND 帧计数==0 且 owner==0xFFFFFFFF(空置) */
    ICUNIT_GOTO_EQUAL(frames[idxPendW].params[0], 1, frames[idxPendW].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPendW].params[1], holderTid, frames[idxPendW].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPendH].params[0], 0, frames[idxPendH].params[0], EXIT);

    /* 5-2 释放前快照语义(los_mux.c:443 埋点在 LOS_MuxPost 入口、释放逻辑之前): POST 帧
     * params[0]==1(释放前仍持锁计数)、params[1]==释放者 tid(owner 即持有者, 跨核所有权证据) */
    ICUNIT_GOTO_EQUAL(frames[idxPostH].params[0], 1, frames[idxPostH].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPostH].params[1], holderTid, frames[idxPostH].params[1], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPostW].params[0], 1, frames[idxPostW].params[0], EXIT);
    ICUNIT_GOTO_EQUAL(frames[idxPostW].params[1], waiterTid, frames[idxPostW].params[1], EXIT);

    /* 5-3 核归属: 持锁者帧在核 0、等待者帧在核 1(单核退化恒 0) */
#if TRACE_SCN_SMP_DUALCORE
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPendH], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostH], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPendW], 1), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostW], 1), TRUE, 0, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPendH], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostH], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPendW], 0), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TRACE_SCN_CPU_IS(frames[idxPostW], 0), TRUE, 0, EXIT);
#endif

    /* 5-4 临界区帧区间不交叉: 持锁者 PEND<临界区标记<等待者 PEND<持锁者 POST<获得标记<等待者 POST */
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPendH], &frames[idxCrit]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxCrit], &frames[idxPendW]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPendW], &frames[idxPostH]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxPostH], &frames[idxGot]), TRUE, 0, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnBefore(&frames[idxGot], &frames[idxPostW]), TRUE, 0, EXIT);

EXIT:
    (VOID)LOS_TaskDelete(holderTid);
    (VOID)LOS_TaskDelete(waiterTid);
    (VOID)LOS_SemDelete(g_scn068GoSem);
    (VOID)LOS_SemDelete(g_scn068Go2Sem);
    (VOID)LOS_SemDelete(g_scn068Go3Sem);
    (VOID)LOS_MuxDelete(g_scn068Mux);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace068(VOID)
{
    TEST_ADD_CASE("ItLosTrace068", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
