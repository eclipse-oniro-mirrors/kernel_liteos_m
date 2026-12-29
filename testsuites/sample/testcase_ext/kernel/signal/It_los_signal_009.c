/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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

/* 用例简要描述: 删除带未处理待决信号的任务, sigInfoList 节点须随任务全量回收 */
#include "It_los_signal.h"
#include "los_memory.h"

static volatile UINT32 g_regFlag009 = 0;

static VOID SigHandler009(INT32 sigNo)
{
    (VOID)sigNo;
}

static VOID SubTask009(VOID)
{
    sigset_t waitSet;

    /* 注册两个信号: 置位本任务 sigSetFlag, 使主任务可向本任务发送 */
    (VOID)LOS_SignalSet(SIGUSR1, SigHandler009);
    (VOID)LOS_SignalSet(SIGUSR2, SigHandler009);
    g_regFlag009 = 1;

    /* 只等 SIGUSR2: 阻塞在 g_waitSignalList(PEND), sigWaitFlag 不含 SIGUSR1 */
    waitSet = (sigset_t)LOS_SIGNAL_MASK(SIGUSR2);
    (VOID)LOS_SignalWait(&waitSet, NULL, LOS_WAIT_FOREVER);
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 auxTid = 0;
    UINT32 loop;
    UINT32 sendRet;
    UINT32 delRet;
    UINT32 memUsedBefore;
    UINT32 memUsedAfter;
    TSK_INIT_PARAM_S taskParam;

    g_regFlag009 = 0;

    /* 基线在创建子任务前取: 子任务栈/TCB 分配后又释放净值为 0, 差值只剩真实泄漏项
     * (首轮取证 delta=-4268 即测量点晚于栈分配所致, 修正后 unfixed 应为 +node 尺寸) */
    memUsedBefore = LOS_MemTotalUsedGet(m_aucSysMem0);

    (VOID)memset_s(&taskParam, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)SubTask009;
    taskParam.usTaskPrio = TASK_PRIO_TEST - 1; /* 高于主任务: 注册+阻塞先于主任务发送 */
    taskParam.pcName = "TaskSig009";

#ifdef LOSCFG_KERNEL_SMP
    taskParam.usCpuAffiMask = CPUID_TO_AFFI_MASK(ArchCurrCpuid());
#endif
    taskParam.uwStackSize = TASK_STACK_SIZE_TEST;
    ret = LOS_TaskCreate(&auxTid, &taskParam);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 有界轮询: 等子任务完成信号注册并阻塞在 SignalWait */
    loop = 0;
    while ((g_regFlag009 == 0) && (loop < 3000)) {
        loop++;
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_regFlag009, 1, g_regFlag009, EXIT);

    /* 发 SIGUSR1: 节点入 sigInfoList; B 等待集合不含它 -> 不唤醒不设标志, 节点滞留 */
    sendRet = LOS_SignalSend(auxTid, SIGUSR1);
    ICUNIT_GOTO_EQUAL(sendRet, LOS_OK, sendRet, EXIT);

    /* 删除 B: 无 SIGNAL 标志保护 -> 放行; sigCB 释放但 sigInfoList 节点泄漏 */
    delRet = LOS_TaskDelete(auxTid);
    ICUNIT_GOTO_EQUAL(delRet, LOS_OK, delRet, EXIT);

    /* 让 idle 任务完成 B 栈回收, 消除瞬时内存抖动 */
    (VOID)LOS_TaskDelay(2);

    memUsedAfter = LOS_MemTotalUsedGet(m_aucSysMem0);
    dprintf("[Signal009] memUsed before=%u after=%u delta=%d (expect 0)\n",
            memUsedBefore, memUsedAfter, (INT32)(memUsedAfter - memUsedBefore));

    /* 修复后契约: 任务删除后其信号资源(含 sigInfoList 节点)必须全部回收 */
    ICUNIT_GOTO_EQUAL(memUsedAfter, memUsedBefore, memUsedAfter, EXIT);

    return LOS_OK;

EXIT:
    (VOID)LOS_TaskDelete(auxTid);
    (VOID)LOS_TaskDelay(2);
    return LOS_OK;
}

VOID ItLosSignal009(VOID)
{
    TEST_ADD_CASE("ItLosSignal009", Testcase, TEST_LOS, TEST_FN_KERNEL_SIGNAL, TEST_LEVEL0, TEST_FUNCTION);
}
