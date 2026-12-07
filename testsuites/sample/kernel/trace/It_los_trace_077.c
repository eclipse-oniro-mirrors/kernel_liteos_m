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
 * @tc.name      ItLosTrace077
 * @tc.desc      在线模式 TraceAgent 发起核亲和（T7，编译门控行）。
 * @tc.coverage branch: OsCreateTraceAgentTask usCpuAffiMask=发起核(los_trace.c:317-318)
 */

/* 用例简要描述: 在线模式 TraceAgent 发起核亲和（T7，编译门控行）
 * 1) TRACE_CONTROL_AGENT=y(在线模式)分支: 扫描任务表(LOS_TaskInfoGet)按任务名定位 TraceAgent 任务,
 *    断言其存在且 LOS_TaskCpuAffiGet 掩码为单 bit(亲和发起核——TraceAgent pinned 不迁移);
 *    双核下单 bit 位号 < 核数;
 * 2) 离线模式(qemu 现行)分支: 注册面回归——Start 使能 + OsTraceIsEnable TRUE
 *    (Agent 不存在的构建下离线链路正常);
 * 3) 通用清理。 */

#if (LOSCFG_TRACE_CONTROL_AGENT == 1)
static BOOL Scn077NameIsTraceAgent(const CHAR *name)
{
    static const CHAR agentName[] = "TraceAgent";
    UINT32 i;

    for (i = 0; i < sizeof(agentName) - 1; i++) { /* 10: "TraceAgent" 长度(不含结尾) */
        if (name[i] != agentName[i]) {
            return FALSE;
        }
    }
    return TRUE;
}
#endif

static UINT32 Testcase(VOID)
{
#if (LOSCFG_TRACE_CONTROL_AGENT == 1)
    UINT32 ret;
    UINT32 tid;
    UINT32 agentTid = (UINT32)-1;
    UINT32 affi;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 扫描任务表定位 TraceAgent */
    for (tid = 0; tid < LOSCFG_BASE_CORE_TSK_LIMIT; tid++) {
        TSK_INFO_S taskInfo = {0};
        if (LOS_TaskInfoGet(tid, &taskInfo) != LOS_OK) {
            continue;
        }
        if (Scn077NameIsTraceAgent(taskInfo.acName)) {
            agentTid = tid;
            break;
        }
    }
    ICUNIT_GOTO_NOT_EQUAL(agentTid, (UINT32)-1, agentTid, EXIT);

    /* Agent 亲和掩码必须单 bit(pinned 发起核不迁移) */
    affi = LOS_TaskCpuAffiGet(agentTid);
    ICUNIT_GOTO_NOT_EQUAL(affi, 0, affi, EXIT);
    ICUNIT_GOTO_EQUAL((affi & (affi - 1)), 0, affi, EXIT); /* 单 bit 判定 */

    /* 基本会话冒烟(在线模式链路可用) */
    LOS_TraceEventMaskSet(TRACE_SEM_FLAG);
    LOS_TraceStop();
    LOS_TraceReset();
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    LOS_TRACE_EASY(0x7, 0xF001);
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, TRACE_USER_DEFAULT_FLAG | 0x7, 0xF001, 0), -1, 0, EXIT);

EXIT:
    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
#else
    /* 步骤2: 离线模式(qemu 现行)注册面回归 */
    ICUNIT_ASSERT_EQUAL(LOS_TraceStart(), LOS_OK, LOS_OK);
    ICUNIT_ASSERT_EQUAL(OsTraceIsEnable(), TRUE, 0);

    LOS_TraceReset();
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
#endif
}

VOID ItLosTrace077(VOID)
{
    TEST_ADD_CASE("ItLosTrace077", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
