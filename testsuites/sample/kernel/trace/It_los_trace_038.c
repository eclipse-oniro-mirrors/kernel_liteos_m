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
 * @tc.name      ItLosTrace038
 * @tc.desc      掩码组合 0x1E00 一次全放开与负向静默。
 * @tc.coverage scenario: 四通道同窗齐备 + mask 未含通道静默(功能不受影响)
 */

/* 用例简要描述: 掩码组合口径：0x1E00=QUE|EVENT|SEM|MUX 一次窗口全放开（四通道帧齐备）+ 负向 mask 未含通道静默（审计不误报、对应 API 返回仍 LOS_OK）
 * 1) 正向窗: mask=0x1E00→Reset→Start→创建队列/信号量/事件/互斥锁四对象→每通道操作一次
 *    (QueueWriteCopy/SemPost/EventWrite/MuxPend+MuxPost)→Stop→遍历: 四类帧同窗齐备;
 * 2) 负向窗: mask=0xA00(仅 QUE|SEM)→Reset→Start→重复同型四通道操作(API 均断言 LOS_OK)→Stop;
 * 3) 断言: 负向窗 EVENT 类帧数==0 且 MUX 类帧数==0(通道静默); QUEUE_RW/SEM_POST 帧数与操作数相等;
 *    mask 只过滤记录不拦截功能;
 * 4) 清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 phase;
    UINT32 queueId = (UINT32)-1;
    UINT32 sem = (UINT32)-1;
    UINT32 mux = (UINT32)-1;
    static EVENT_CB_S eventCb;
    UINT32 msg = 0xF1;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    (VOID)memset_s(&eventCb, sizeof(EVENT_CB_S), 0, sizeof(EVENT_CB_S));

    for (phase = 0; phase < 2; phase++) { /* 2: 正向窗+负向窗 */
        /* 开窗: 正向 0x1E00 / 负向 0xA00(仅 QUE|SEM) */
        if (phase == 0) {
            LOS_TraceEventMaskSet(0x1E00); /* QUE|EVENT|SEM|MUX = 0x200|0x400|0x800|0x1000 */
        } else {
            LOS_TraceEventMaskSet(TRACE_QUE_FLAG | TRACE_SEM_FLAG);
        }
        LOS_TraceStop();
        LOS_TraceReset();
        ret = LOS_TraceStart();
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

        /* 四通道全部执行(对象每窗重建) */
        ret = LOS_QueueCreate("scn038q", 2, &queueId, 0, 4); /* 2: len; 4: msgSize */
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ret = LOS_SemCreate(0, &sem);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ret = LOS_EventInit(&eventCb);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ret = LOS_MuxCreate(&mux);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

        ret = LOS_QueueWriteCopy(queueId, &msg, sizeof(UINT32), 0);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ret = LOS_SemPost(sem);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ret = LOS_EventWrite(&eventCb, 0x1);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ret = LOS_MuxPend(mux, 0);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ret = LOS_MuxPost(mux);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

        LOS_TraceStop();
        head = LOS_TraceRecordGet();
        ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
        frames = TraceScnFrames(head, &frameCnt);
        ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

        if (phase == 0) {
            /* 正向窗: 四类帧同窗齐备(0x1E00 一次放开的用户习惯用法成立) */
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_RW, queueId) >= 1, TRUE, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_POST, sem) >= 1, TRUE, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_WRITE, (UINTPTR)&eventCb) >= 1, TRUE, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_PEND, mux) >= 1, TRUE, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_POST, mux) >= 1, TRUE, 0, EXIT);
        } else {
            /* 负向窗: EVENT/MUX 通道静默(帧数==0, 审计不误报) */
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_CREATE, TRACE_SCN_ID_ANY), 0, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, EVENT_WRITE, TRACE_SCN_ID_ANY), 0, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_CREATE, TRACE_SCN_ID_ANY), 0, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_PEND, TRACE_SCN_ID_ANY), 0, 0, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, MUX_POST, TRACE_SCN_ID_ANY), 0, 0, EXIT);
            /* 未静默通道帧数与操作数相等; 被静默通道功能不受 mask 影响(API 已断言 LOS_OK) */
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, QUEUE_RW, queueId), 1, 1, EXIT);
            ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_POST, sem), 1, 1, EXIT);
        }

        /* 逐窗清理对象(下一窗重建) */
        (VOID)LOS_QueueDelete(queueId);
        (VOID)LOS_SemDelete(sem);
        (VOID)LOS_EventDestroy(&eventCb);
        (VOID)LOS_MuxDelete(mux);
        queueId = (UINT32)-1;
        sem = (UINT32)-1;
        mux = (UINT32)-1;
    }

EXIT:
    (VOID)LOS_QueueDelete(queueId);
    (VOID)LOS_SemDelete(sem);
    (VOID)LOS_EventDestroy(&eventCb);
    (VOID)LOS_MuxDelete(mux);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace038(VOID)
{
    TEST_ADD_CASE("ItLosTrace038", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
