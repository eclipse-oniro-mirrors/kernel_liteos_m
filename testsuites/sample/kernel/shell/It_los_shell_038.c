/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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

#include "It_los_shell.h"
#include "shcmd.h"
#include "shmsg.h"
#include "shell_pri.h"
#include "los_task.h"
#include "los_memory.h"

#if (LOSCFG_USE_SHELL == 1)

#define SHELL038_WAIT_LOOPS 200
#define SHELL038_WAIT_TICKS 5
#define SHELL038_CALL_WAIT_LOOPS 1000
#define SHELL038_CMD "tc_deinit038"

static volatile UINT32 g_deinit038Calls;

static UINT32 TestShell038Hook(UINT32 argc, const CHAR **argv)
{
    (VOID)argc;
    (VOID)argv;
    g_deinit038Calls++;
    return 0;
}

static VOID TestShell038Sink(const CHAR *fmt, ...)
{
    (VOID)fmt;
}

static VOID TestShell038ResetLine(ShellCB *shellCB)
{
    shellCB->shellBufOffset = 0;
    (VOID)memset_s(shellCB->shellBuf, SHOW_MAX_LEN, 0, SHOW_MAX_LEN);
}

static VOID TestShell038RunCmd(ShellCB *shellCB, const CHAR *cmd)
{
    CmdKeyLink *cmdKeyLink = (CmdKeyLink *)shellCB->cmdKeyLink;

    KEY_LOCK(shellCB);
    OsShellCmdPush(cmd, cmdKeyLink);
    KEY_UNLOCK(shellCB);
    (VOID)LOS_EventWrite(&shellCB->shellEvent, SHELL_CMD_PARSE_EVENT);
}

/* 取当前历史条数; 历史链表由 ShellTask 在持锁状态下修改, 读取时同样加锁 */
static UINT32 TestShell038HistoryCount(ShellCB *shellCB)
{
    CmdKeyLink *cmdHistory = (CmdKeyLink *)shellCB->cmdHistoryKeyLink;
    UINT32 count;

    HISTORY_LOCK(shellCB);
    count = cmdHistory->count;
    HISTORY_UNLOCK(shellCB);
    return count;
}

/* 轮询直到命令回调执行了 expectCalls 次、历史条数达到 expectCount。
 * 回调计数和历史条数都是业务上可见的完成标志: 不依赖命令队列的状态,
 * 也保证用例清理历史时, ShellTask 已经把这条命令写入历史 */
static UINT32 TestShell038WaitDone(ShellCB *shellCB, UINT32 expectCalls, UINT32 expectCount)
{
    UINT32 loop;

    for (loop = 0; loop < SHELL038_CALL_WAIT_LOOPS; loop++) {
        if ((g_deinit038Calls == expectCalls) && (TestShell038HistoryCount(shellCB) == expectCount)) {
            return LOS_OK;
        }
        (VOID)LOS_TaskDelay(1);
    }
    return LOS_NOK;
}

/* 轮询直到两个任务句柄都查不到状态(任务已退出) */
static UINT32 TestShell038TasksGone(UINT32 shellTask, UINT32 entryTask)
{
    UINT32 loop;
    UINT32 status = 0;

    for (loop = 0; loop < SHELL038_WAIT_LOOPS; loop++) {
        if ((LOS_TaskStatusGet(shellTask, &status) != LOS_OK) &&
            (LOS_TaskStatusGet(entryTask, &status) != LOS_OK)) {
            return LOS_OK;
        }
        (VOID)LOS_TaskDelay(SHELL038_WAIT_TICKS);
    }
    return LOS_NOK;
}

/* 经真实管道执行的命令会进入有界历史环, 用例结束前清空, 避免在套件泄漏统计中体现为堆增量 */
static VOID TestShell038ClearHistory(ShellCB *shellCB)
{
    CmdKeyLink *cmdHistory = (CmdKeyLink *)shellCB->cmdHistoryKeyLink;
    CmdKeyLink *node = NULL;

    HISTORY_LOCK(shellCB);
    while (!LOS_ListEmpty(&cmdHistory->list)) {
        node = LOS_DL_LIST_ENTRY(cmdHistory->list.pstNext, CmdKeyLink, list);
        LOS_ListDelete(&node->list);
        (VOID)LOS_MemFree(m_aucSysMem0, node);
    }
    cmdHistory->count = 0;
    shellCB->cmdMaskKeyLink = shellCB->cmdHistoryKeyLink;
    HISTORY_UNLOCK(shellCB);
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;
    UINT32 status = 0;
    UINT32 oldShellTask;
    UINT32 oldEntryTask;
    ShellCB *oldCB = NULL;
    ShellCB *newCB = NULL;
    const CHAR *tabLine = "hel";

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    oldCB = OsGetShellCb();
    ICUNIT_ASSERT_EQUAL(oldCB != NULL, 1, 0);
    oldShellTask = oldCB->shellTaskHandle;
    oldEntryTask = oldCB->shellEntryHandle;

    /* F-Pos: 已初始化时重复初始化幂等, 控制块不变 */
    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(OsGetShellCb() == oldCB, 1, 0);

    g_deinit038Calls = 0;
    ret = osCmdReg(CMD_TYPE_EX, SHELL038_CMD, XARGS, TestShell038Hook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: 卸载后全局控制块清空, 两个 shell 任务退出 */
    ret = (UINT32)OsShellDeinit(0); /* 0:console id, 本仓无 console 子系统 */
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(OsGetShellCb() == NULL, 1, 0, EXIT);
    ret = TestShell038TasksGone(oldShellTask, oldEntryTask);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Neg: 未初始化时卸载返回 -1 */
    ret = (UINT32)OsShellDeinit(0); /* 0:console id */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)-1, ret, EXIT);

    /* F-Pos: 重新初始化成功; 工作目录复位为根, 行缓冲为空; 两个 shell 任务重新建立 */
    ret = OsShellInit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    newCB = OsGetShellCb();
    ICUNIT_GOTO_EQUAL(newCB != NULL, 1, 0, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(newCB->shellWorkingDirectory, "/", 0, EXIT);
    ICUNIT_GOTO_EQUAL(newCB->shellBufOffset, 0, newCB->shellBufOffset, EXIT);
    ICUNIT_GOTO_EQUAL((UINT32)newCB->shellBuf[0], 0, newCB->shellBuf[0], EXIT);
    ret = LOS_TaskStatusGet(newCB->shellTaskHandle, &status);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_TaskStatusGet(newCB->shellEntryHandle, &status);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: 命令表在卸载/重建后保持可用; 重建后的 ShellTask 能经真实管道执行命令 */
    ret = ShellMsgParse("help");
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestShell038RunCmd(newCB, SHELL038_CMD);
    ret = TestShell038WaitDone(newCB, 1, 1); /* 1:回调执行 1 次, 历史新增 1 条 */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_deinit038Calls, 1, g_deinit038Calls, EXIT);

    /* F-Pos: 行编辑与补全在重建后的控制块上可用 */
    TestShell038ResetLine(newCB);
    for (loop = 0; tabLine[loop] != '\0'; loop++) {
        ShellCmdLineParse(tabLine[loop], TestShell038Sink, newCB);
    }
    ShellCmdLineParse('\t', TestShell038Sink, newCB);
    ICUNIT_GOTO_STRING_EQUAL(newCB->shellBuf, "help", 0, EXIT);
    ICUNIT_GOTO_EQUAL(newCB->shellBufOffset, 4, newCB->shellBufOffset, EXIT); /* 4:len("help") */

EXIT:
    /* 兜底: 卸载之后断言失败时 shell 处于未初始化状态, 这里重新初始化, 避免影响后续用例 */
    (VOID)OsShellInit();
    newCB = OsGetShellCb();
    if (newCB != NULL) {
        /* 清理: 清历史(堆净零), 复位行缓冲 */
        TestShell038ResetLine(newCB);
        TestShell038ClearHistory(newCB);
    }
#ifdef LOSCFG_CMD_UNLOAD
    ret = OsShellCmdDelete((CHAR *)SHELL038_CMD);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell038
 * @tc.desc     验证 shell 卸载/重初始化(OsShellDeinit/OsShellInit)往返: 已初始化时重复初始化幂等;
 *              卸载后全局控制块清空且两个 shell 任务退出; 未初始化时卸载返回 -1;
 *              重新初始化后工作目录复位为根、行缓冲为空、两个 shell 任务重新建立;
 *              命令表保持可用, 重建后的 ShellTask 能经真实管道执行命令; 行编辑与补全可用
 */
VOID ItLosShell038(VOID)
{
    TEST_ADD_CASE("ItLosShell038", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_USE_SHELL == 1 */
