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
 * @tc.name      ItLosTrace061
 * @tc.desc      事件型值隔离边界：TYPE 低 4 位与型值空间不串扰。
 * @tc.coverage branch: 用户型值域 0xFFFFFFF0~FFFFFFFF 与内核型值域完全隔离
 */

/* 用例简要描述: 事件型值隔离边界：TYPE 低 4 位两端（0x0/0xF）落型正确、0x11 与 0x1 同型别名、误传内核型值（0x803）仍落用户区（0xFFFFFFF3）不与真实内核 SEM_POST 帧串扰——用户帧 eventType 全部≥0xFFFFFFF0、内核帧全部<0x10000 两集合无交集（隔离判定）
 * 1) mask=SEM(0x800, 兼开 SEM 内核帧)+先建信号量再清窗;
 * 2) 发 EASY(0x0, ID_T0)与 EASY(0xF, ID_TF)(低 4 位两端);
 * 3) 发 EASY(0x11, ID_AL)(越 16 别名)与 EASY(0x803, ID_KN)(误传内核型值 SEM_POST);
 * 4) LOS_SemPost(真实内核 SEM_POST);
 * 5) Stop→遍历: ID_T0 帧==0xFFFFFFF0/ID_TF 帧==0xFFFFFFFF(两端齐); ID_AL 帧==0xFFFFFFF1
 *    (0x11 与 TYPE=0x1 同型); ID_KN 帧==0xFFFFFFF3≠0x803(误传仍落用户区);
 *    真实内核 SEM_POST 帧 eventType==0x803 且 identity==句柄, 与用户帧并存互不串扰
 *    (用户帧全≥0xFFFFFFF0, 内核帧全<0x10000, 无交集);
 * 6) 清理。 */

#define SCN061_ID_T0 0xE0
#define SCN061_ID_TF 0xEF
#define SCN061_ID_AL 0xEA


static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 sem = (UINT32)-1;
    UINT32 i;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    INT32 idx;

    ret = LOS_SemCreate(1, &sem); /* 1: 空锁无等待者 */
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 步骤1: mask=SEM+清窗 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 低 4 位两端 */
    LOS_TRACE_EASY(0x0, SCN061_ID_T0);
    LOS_TRACE_EASY(0xF, SCN061_ID_TF);
    /* 步骤3: 越界别名与误传内核型值 */
    LOS_TRACE_EASY(0x11, SCN061_ID_AL); /* 0x11: 越 16 → 与 TYPE=0x1 同型(低 4 位有效) */
    LOS_TRACE_EASY(0x803, 0xE3); /* 0x803: 误传内核型值仍落用户区(0xFFFFFFF3) */
    /* 步骤4: 真实内核 SEM_POST */
    ret = LOS_SemPost(sem);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤5: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 两端齐: ID_T0==0xFFFFFFF0, ID_TF==0xFFFFFFFF */
    idx = TraceScnIndex(frames, frameCnt, 0xFFFFFFF0, SCN061_ID_T0, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    idx = TraceScnIndex(frames, frameCnt, 0xFFFFFFFF, SCN061_ID_TF, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    /* 5-2 别名: 0x11 与 TYPE=0x1 同型(帧==0xFFFFFFF1) */
    idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x1, SCN061_ID_AL, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    /* 5-3 误传内核型值仍落用户区: 帧==0xFFFFFFF3 != 0x803 */
    idx = TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x3, 0xE3, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    /* 5-4 真实内核帧与用户帧隔离并存: 用户帧全部 ≥0xFFFFFFF0, 内核帧全部 <0x10000 */
    idx = TraceScnIndex(frames, frameCnt, SEM_POST, sem, 0);
    ICUNIT_GOTO_NOT_EQUAL(idx, -1, idx, EXIT);
    ICUNIT_GOTO_EQUAL(frames[idx].identity, sem, frames[idx].identity, EXIT);
    for (i = 0; i < frameCnt; i++) {
        if (frames[i].eventType == 0) {
            continue;
        }
        if (frames[i].eventType >= TRACE_USER_DEFAULT_FLAG) {
            ICUNIT_GOTO_EQUAL(frames[i].eventType < 0x10000, FALSE, frames[i].eventType, EXIT);
        } else {
            ICUNIT_GOTO_EQUAL(frames[i].eventType < 0x10000, TRUE, frames[i].eventType, EXIT);
        }
    }

EXIT:
    (VOID)LOS_SemDelete(sem);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace061(VOID)
{
    TEST_ADD_CASE("ItLosTrace061", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
