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
 * @tc.name      ItLosTrace043
 * @tc.desc      用户 HwiFilterHook 对真实中断流的生效与恢复。
 * @tc.coverage branch: OsTraceHwiFilter 用户 hook OR 叠加(按帧 identity 逐帧判定)
 */

/* 用例简要描述: 用户 HwiFilterHook 对真实中断流的生效与恢复：注册后响应帧被滤而 API 帧保留（hook 按帧 identity 过滤——只滤响应层号，API 层帧保留），注销后帧恢复
 * 20261130 场景包含归并: 原 ItLosTrace005（旧编号）(HwiFilterHook 机制层, LOS_TRACE 直发事件)经包含分析确认其负载与分支(hook!=NULL 且返回 TRUE 滤帧/返回 FALSE 放行/注销恢复)均被本例真实中断流覆盖且断言更强，该用例裁撤归档于批次目录 去重合并归档/。
 * 1) mask=HWI(0x20); 创建+使能测试中断;
 * 2) 注册 hook(过滤值=响应层 identity, Cortex-M=外部号+16);
 * 3) 触发+delay(1)→阶段一被滤: 响应层 IN/OUT 帧==0 而 API 层 TRIGGER 帧仍在;
 * 4) 注销 hook 后再触发+delay(1)→阶段二恢复: 恰 1 对 IN/OUT;
 * 5) Stop→遍历: 全窗 TRIGGER 恰 2、IN/OUT 各恰 1(阶段一被滤未入窗);
 * 6) 清理(hook 注销)。 */

static VOID Scn043HwiHandler(VOID *parm)
{
    (VOID)parm;
}

static BOOL Scn043HwiFilter(UINT32 hwiNum)
{
    return (hwiNum == (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE) ? TRUE : FALSE; /* 过滤响应层槽号 */
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 vecId = (UINT32)HWI_NUM_TEST + TRACE_SCN_HWI_VEC_BASE;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 归一(HWI)+测试中断 */
    LOS_TraceEventMaskSet(TRACE_HWI_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiCreate(HWI_NUM_TEST, 2, 0, (HWI_PROC_FUNC)Scn043HwiHandler, NULL); /* 2: 优先级 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_HwiEnable(HWI_NUM_TEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 注册过滤 hook(作用于响应层 identity) */
    LOS_TraceHwiFilterHookReg(Scn043HwiFilter);

    /* 步骤3: 阶段一(被滤): 触发后响应帧被 hook 滤除, API 帧保留 */
    LOS_HwiTrigger(HWI_NUM_TEST);
    LOS_TaskDelay(1); /* 1: 等 ISR 派发完成 */

    /* 步骤4: 注销后阶段二(恢复): 再触发恰 1 对 IN/OUT */
    LOS_TraceHwiFilterHookReg(NULL);
    LOS_HwiTrigger(HWI_NUM_TEST);
    LOS_TaskDelay(1); /* 1: 等 ISR 派发完成 */
    (VOID)TestHwiDelete(HWI_NUM_TEST);

    /* 步骤5: Stop 后遍历 */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 全窗 TRIGGER 恰 2(API 层帧不受 hook 影响, 两阶段各 1);
     * [20261130 板级口径] riscv(PLIC) 响应层帧 identity 与 API 层同号(VEC_BASE=0)——
     * 阶段一用户 hook 按号过滤时 API 层 TRIGGER 帧一并被滤(Cortex-M 依赖+16 层差可分);
     * 按 Arch 真实语义分置断言: riscv TRIGGER 恰 1(仅阶段二) */
#if (TRACE_SCN_HWI_VEC_BASE == 0)
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST), 1, 1, EXIT);
#else
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_TRIGGER, HWI_NUM_TEST), 2, 2, EXIT);
#endif
    /* 5-2 IN/OUT 各恰 1(阶段一被滤, 阶段二恢复)——hook 按帧 identity 逐帧判定 */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_IN, vecId), 1, 1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, HWI_RESPONSE_OUT, vecId), 1, 1, EXIT);

EXIT:
    LOS_TraceHwiFilterHookReg(NULL);
    (VOID)TestHwiDelete(HWI_NUM_TEST);
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}

VOID ItLosTrace043(VOID)
{
    TEST_ADD_CASE("ItLosTrace043", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
