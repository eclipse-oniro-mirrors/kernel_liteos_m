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
 * @tc.name      ItLosTrace079
 * @tc.desc      单核退化不变量：cpuId 恒 0、全局序连续、双分支编译自检（qemu 立即可执行）。
 * @tc.coverage branch: CORE_MSG 单核退化值(cpuId==0) + EVENT_COUNT 单调 + 双分支编译对称自检
 */

/* 用例简要描述: 单核退化不变量：cpuId 恒 0、全局序连续、双分支编译自检（qemu 立即可执行）
 * 1) 归一化会话: MaskSet(SEM)→Stop→Reset→Start(窗口纯 EASY 注入);
 * 2) 本任务内联灌 10 条 EASY(0x7)(0xC000+i)后 Stop 封窗(单发射者);
 * 3) 遍历: 帧数恰 10; 全帧唯一核归属——单生产者所在核(单核板恒 0, SMP 板 < 核数且帧间两两相等);
 *    hwiActive==0(任务上下文发射); eventCount 排序后严格 +1(单核全局序);
 *    identity 沿全局序严格递增;
 * 4) 双分支编译自检: TRACE_SCN_SMP_DUALCORE 双分支在单核板以退化值运行(SMP 板以真值运行),
 *    断言经编译期常量分流——构建漂移即编译失败/断言失败;
 * 5) 通用清理。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 firstCpu = 0xFFFFFFFF;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;
    UINT32 order[128]; /* 128: 帧环容量上限拷贝(PR1372 qemu 4096 缓冲后帧环 69>64 旧界) */
    UINT32 ordCnt;
    UINT32 k;

    /* 步骤1: 归一化会话 */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(OsTraceIsEnable(), TRUE, 0, EXIT);

    /* 步骤2: 单发射者内联灌入 */
    for (i = 0; i < 10; i++) { /* 10: 注入事件数 */
        LOS_TRACE_EASY(0x7, 0xC000 + i);
    }

    /* 步骤3: Stop 封窗→遍历 */
    LOS_TraceStop();
    LOS_TraceRecordDump(FALSE);
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(TraceScnCountValid(frames, frameCnt), 10, 10, EXIT);
    ordCnt = TraceScnSortedIdx(frames, frameCnt, order, 128);
    ICUNIT_GOTO_EQUAL(ordCnt, 10, ordCnt, EXIT);

    for (k = 0; k < ordCnt; k++) {
        TraceEventFrame *f = &frames[order[k]];
        UINT32 cpu = TraceScnCpuIdOf(f);
        ICUNIT_GOTO_EQUAL(f->eventType, TRACE_USER_DEFAULT_FLAG | 0x7, k, EXIT);
        ICUNIT_GOTO_EQUAL(TRACE_SCN_HWI_ACTIVE_IS(*f, 0), TRUE, k, EXIT); /* 任务上下文发射 */
        if (firstCpu == 0xFFFFFFFF) {
            firstCpu = cpu;
#if TRACE_SCN_SMP_DUALCORE
            ICUNIT_GOTO_EQUAL((cpu < LOSCFG_KERNEL_SMP_CORE_NUM), TRUE, cpu, EXIT);
#else
            ICUNIT_GOTO_EQUAL(cpu, 0, cpu, EXIT); /* 单核退化: cpuId 恒 0 */
#endif
        } else {
            ICUNIT_GOTO_EQUAL(cpu, firstCpu, cpu, EXIT); /* 单发射者全帧同核 */
        }
        if (k > 0) {
            ICUNIT_GOTO_EQUAL(f->eventCount - frames[order[k - 1]].eventCount, 1, k, EXIT); /* 严格 +1 */
            ICUNIT_GOTO_EQUAL((UINT32)f->identity > (UINT32)frames[order[k - 1]].identity, TRUE, k, EXIT);
        }
    }

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace079(VOID)
{
    TEST_ADD_CASE("ItLosTrace079", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
