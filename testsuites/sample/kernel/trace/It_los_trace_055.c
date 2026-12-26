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
 * @tc.name      ItLosTrace055
 * @tc.desc      负向：缓冲耗尽——lite 环满丢弃与帧环覆盖共存。
 * @tc.coverage branch: lite 环满丢新(不覆盖不计数) + 帧环满覆盖最旧——两层耗尽行为不同(源码结论)
 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 cap;
    UINT32 total;
    UINT32 order[128]; /* 128: 帧环容量上限拷贝(PR1372 qemu 4096 缓冲后帧环 69>64 旧界) */
    UINT32 ordCnt = 0;
    UINT32 a, b;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 归一(SEM 单模块掩码——EASY 恒过任意非零 mask, 同时滤除 TASK/HWI 类 packer
     * 每 tick 空转帧, 保证窗口内只有注入事件, "最早灌入被淘汰"可精确断言) */
    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    cap = (head->totalLen - head->frameOffset) / head->frameSize;

    /* 步骤2: 单任务无让出超量灌入(> lite 256 + 帧 cap, 两层耗尽) */
    total = 256 + cap + 100; /* lite 环容量+帧容量+余量 */
    for (i = 0; i < total; i++) {
        LOS_TRACE_EASY(0x7, i); /* 0x7: 型号; identity=i 单调特征 */
    }

    /* 步骤3: Stop 同步 flush→dump→遍历 */
    frames = TraceScnCapture(&head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 4-1 帧环满: 非零帧数==cap(帧层耗尽=覆盖最旧, 无空槽) */
    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), cap, cap, EXIT);
    for (i = 0; (i < frameCnt) && (ordCnt < 128); i++) {
        if (frames[i].eventType != 0) {
            /* 4-2 每帧结构完整: 全为注入型(0xFFFFFFF7), 窗内无其它来源帧混入 */
            ICUNIT_GOTO_EQUAL(frames[i].eventType, TRACE_USER_DEFAULT_FLAG | 0x7, frames[i].eventType, EXIT);
            order[ordCnt++] = i;
        }
    }
    ICUNIT_GOTO_EQUAL(ordCnt, cap, ordCnt, EXIT);
    /* 4-3 按 eventCount 升序后严格 +1(丢弃不计数不跳号——两层耗尽不产生数据损坏) */
    for (a = 1; a < ordCnt; a++) { /* 插入排序 */
        UINT32 key = order[a];
        for (b = a; (b > 0) && (frames[order[b - 1]].eventCount > frames[key].eventCount); b--) {
            order[b] = order[b - 1];
        }
        order[b] = key;
    }
    for (a = 1; a < ordCnt; a++) {
        ICUNIT_GOTO_EQUAL(frames[order[a]].eventCount - frames[order[a - 1]].eventCount, 1, a, EXIT);
    }
    /* 4-4 时间序(identity 自最旧位起单调不减——最后进入 lite 环的 N 条保留, 最早灌入被两层耗尽淘汰) */
    for (a = 1; a < ordCnt; a++) {
        ICUNIT_GOTO_EQUAL(frames[order[a]].identity >= frames[order[a - 1]].identity, TRUE, a, EXIT);
    }

EXIT:
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace055(VOID)
{
    TEST_ADD_CASE("ItLosTrace055", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
