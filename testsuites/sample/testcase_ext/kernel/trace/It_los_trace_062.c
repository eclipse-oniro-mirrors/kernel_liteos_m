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
 * @tc.name      ItLosTrace062
 * @tc.desc      高频灌入与缓冲环绕：最新保留/满丢弃不崩。
 * @tc.coverage branch: 帧环环绕保留最新 cap 条(identity 集合无空洞)
 * [去重修订 2026-11-26] 阶段B(中间环满丢 mega burst)与 ItLosTrace055 同场景弱化重复, 已裁撤归 195 承载
 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 cap;
    UINT32 minId = 0xFFFFFFFF;
    UINT32 maxId = 0;
    UINT32 validCnt;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 归一(MEM 掩码滤内核帧, 窗口纯用户) */
    ret = TraceScnSessionBegin(TRACE_MEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;

    /* 步骤2: 阶段A(120>cap 帧环环绕) */
    for (i = 0; i < 120; i++) { /* 120: 灌入量(>cap) */
        LOS_TRACE_EASY(0x1, i); /* 0x1: 型号, identity=i */
    }
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    validCnt = 0;
    minId = 0xFFFFFFFF;
    maxId = 0;
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == 0) || (frames[i].eventType != (TRACE_USER_DEFAULT_FLAG | 0x1))) {
            continue;
        }
        validCnt++;
        if (frames[i].identity < minId) {
            minId = (UINT32)frames[i].identity;
        }
        if (frames[i].identity > maxId) {
            maxId = (UINT32)frames[i].identity;
        }
    }
    /* 用户帧恰 cap 条且保留最新(区间 [120-cap, 119] 无空洞) */
    ICUNIT_GOTO_EQUAL(validCnt, cap, validCnt, EXIT);
    ICUNIT_GOTO_EQUAL(maxId, 119, maxId, EXIT); /* 119: 最新保留 */
    ICUNIT_GOTO_EQUAL(maxId - minId + 1, cap, maxId - minId, EXIT); /* identity 连续无空洞 */

    /* 步骤3(已裁撤): 阶段B"中间环 256 满丢 mega burst"与 ItLosTrace055(406 条两层耗尽,
     * 断言更强: 结构完整+eventCount 严格+1+identity 单调)同场景弱化重复——2026-11-26 检视
     * 去重批次裁撤, 该语义由 055 常态承载; 本用例保留阶段A(帧环环绕保留最新+identity 无空洞)。*/

EXIT:
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace062(VOID)
{
    TEST_ADD_CASE("ItLosTrace062", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
