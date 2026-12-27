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

#define SHELL034_WAIT_TICKS 5
#define SHELL034_CALL_WAIT_LOOPS 1000
#define SHELL034_CMD "tc_line034"
#define SHELL034_KEY_ESC 0x1b
#define SHELL034_KEY_SEQ '['

static volatile UINT32 g_line034Calls;
static UINT32 g_line034Argc;
static CHAR g_line034Arg0[CMD_KEY_LEN];

static UINT32 TestShell034Hook(UINT32 argc, const CHAR **argv)
{
    g_line034Argc = argc;
    g_line034Arg0[0] = '\0';
    if ((argv != NULL) && (argc > 0) && (argv[0] != NULL)) {
        (VOID)strncpy_s(g_line034Arg0, CMD_KEY_LEN, argv[0], CMD_KEY_LEN - 1);
    }
    g_line034Calls++; /* 参数写完后再更新计数, 用例等到计数变化时参数已经就绪 */
    return 0;
}

static VOID TestShell034Sink(const CHAR *fmt, ...)
{
    (VOID)fmt;
}

static VOID TestShell034Type(ShellCB *shellCB, const CHAR *str)
{
    UINT32 i;

    for (i = 0; str[i] != '\0'; i++) {
        ShellCmdLineParse(str[i], TestShell034Sink, shellCB);
    }
}

static VOID TestShell034ResetLine(ShellCB *shellCB)
{
    shellCB->shellBufOffset = 0;
    (VOID)memset_s(shellCB->shellBuf, SHOW_MAX_LEN, 0, SHOW_MAX_LEN);
}

/* 轮询直到命令回调执行了 expect 次; 回调计数是业务上可见的完成标志, 不依赖命令队列的状态 */
static UINT32 TestShell034WaitCalls(UINT32 expect)
{
    UINT32 loop;

    for (loop = 0; loop < SHELL034_CALL_WAIT_LOOPS; loop++) {
        if (g_line034Calls == expect) {
            return LOS_OK;
        }
        (VOID)LOS_TaskDelay(1);
    }
    return LOS_NOK;
}

/* 回车派发的命令会进入有界历史环, 用例结束前清空, 避免在套件泄漏统计中体现为堆增量 */
static VOID TestShell034ClearHistory(ShellCB *shellCB)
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
    ShellCB *shellCB = NULL;
    CHAR savedDir[PATH_MAX] = {0};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    shellCB = OsGetShellCb();
    ICUNIT_ASSERT_EQUAL(shellCB != NULL, 1, 0);

    g_line034Calls = 0;
    ret = osCmdReg(CMD_TYPE_EX, SHELL034_CMD, XARGS, TestShell034Hook);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 前置: 清空历史, 方向键用例不受前面用例遗留历史的影响 */
    TestShell034ClearHistory(shellCB);
    TestShell034ResetLine(shellCB);
    (VOID)strcpy_s(savedDir, PATH_MAX, shellCB->shellWorkingDirectory);

    /* F-Pos: 普通字符逐个入缓冲 */
    TestShell034Type(shellCB, "help");
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 4, shellCB->shellBufOffset); /* 4:len("help") */
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "help", 0);

    /* F-Pos: 退格(0x08 与 0x7F)删除末字符 */
    ShellCmdLineParse('\b', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 3, shellCB->shellBufOffset); /* 3:len("hel") */
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "hel", 0);
    ShellCmdLineParse(0x7F, TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 2, shellCB->shellBufOffset); /* 2:len("he") */
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "he", 0);

    /* F-Neg: 缓冲为空时继续退格, 偏移不下溢 */
    ShellCmdLineParse('\b', TestShell034Sink, shellCB);
    ShellCmdLineParse('\b', TestShell034Sink, shellCB);
    ShellCmdLineParse('\b', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 0, shellCB->shellBufOffset);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "", 0);

    /* F-Pos: '\n' 与 '\0' 被忽略 */
    ShellCmdLineParse('\n', TestShell034Sink, shellCB);
    ShellCmdLineParse('\0', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 0, shellCB->shellBufOffset);

    /* F-Pos: Tab 键路由到补全, hel 补全为 help */
    TestShell034Type(shellCB, "hel");
    ShellCmdLineParse('\t', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 4, shellCB->shellBufOffset);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "help", 0);

    /* F-Pos: 方向键序列被识别为控制序列, 不插入字符, 状态机复位 */
    ShellCmdLineParse(SHELL034_KEY_ESC, TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellKeyType != 0, 1, shellCB->shellKeyType);
    ShellCmdLineParse(SHELL034_KEY_SEQ, TestShell034Sink, shellCB);
    ShellCmdLineParse('A', TestShell034Sink, shellCB); /* UP: 历史为空, 缓冲不变 */
    ShellCmdLineParse(SHELL034_KEY_ESC, TestShell034Sink, shellCB);
    ShellCmdLineParse(SHELL034_KEY_SEQ, TestShell034Sink, shellCB);
    ShellCmdLineParse('B', TestShell034Sink, shellCB); /* DOWN */
    ShellCmdLineParse(SHELL034_KEY_ESC, TestShell034Sink, shellCB);
    ShellCmdLineParse(SHELL034_KEY_SEQ, TestShell034Sink, shellCB);
    ShellCmdLineParse('C', TestShell034Sink, shellCB); /* RIGHT */
    ShellCmdLineParse(SHELL034_KEY_ESC, TestShell034Sink, shellCB);
    ShellCmdLineParse(SHELL034_KEY_SEQ, TestShell034Sink, shellCB);
    ShellCmdLineParse('D', TestShell034Sink, shellCB); /* LEFT */
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 4, shellCB->shellBufOffset);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "help", 0);
    ICUNIT_ASSERT_EQUAL(shellCB->shellKeyType, 0, shellCB->shellKeyType);

    /* F-Pos: 超长输入不越界: 缓冲保持 NUL 结尾, 紧随其后的工作目录字段不被破坏 */
    TestShell034ResetLine(shellCB);
    for (loop = 0; loop < (SHOW_MAX_LEN + 16); loop++) { /* 16:超出缓冲长度的多余字符 */
        ShellCmdLineParse('a', TestShell034Sink, shellCB);
    }
    ICUNIT_ASSERT_EQUAL((UINT32)shellCB->shellBuf[SHOW_MAX_LEN - 1], 0, shellCB->shellBuf[SHOW_MAX_LEN - 1]);
    for (loop = 0; loop < (SHOW_MAX_LEN - 1); loop++) {
        if (shellCB->shellBuf[loop] != 'a') {
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(loop, SHOW_MAX_LEN - 1, loop);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellWorkingDirectory, savedDir, 0);

    /* F-Pos: 回车把当前行派发给 ShellTask, 经真实管道执行, 偏移复位 */
    TestShell034ResetLine(shellCB);
    TestShell034Type(shellCB, SHELL034_CMD " a1");
    ShellCmdLineParse('\r', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 0, shellCB->shellBufOffset);
    ret = TestShell034WaitCalls(1); /* 1: 派发的命令执行一次 */
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(g_line034Calls, 1, g_line034Calls);
    ICUNIT_ASSERT_EQUAL(g_line034Argc, 1, g_line034Argc);
    ICUNIT_ASSERT_STRING_EQUAL(g_line034Arg0, "a1", 0);

    /* F-Neg: 空行回车不派发命令 */
    ShellCmdLineParse('\r', TestShell034Sink, shellCB);
    (VOID)LOS_TaskDelay(SHELL034_WAIT_TICKS); /* 等待一段时间, 确认没有命令被延迟执行 */
    ICUNIT_ASSERT_EQUAL(g_line034Calls, 1, g_line034Calls);

    /* 清理: 清历史(堆净零), 复位行缓冲 */
    TestShell034ClearHistory(shellCB);
    TestShell034ResetLine(shellCB);
#ifdef LOSCFG_CMD_UNLOAD
    ret = OsShellCmdDelete((CHAR *)SHELL034_CMD);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell034
 * @tc.desc     验证行编辑(ShellCmdLineParse): 普通字符逐个入缓冲; 退格 0x08/0x7F 删除末字符,
 *              空缓冲不下溢; '\n'/'\0' 忽略; Tab 路由到补全(hel->help);
 *              方向键序列不插入字符且状态机复位; 超长输入保持 NUL 结尾且不破坏相邻字段;
 *              回车经真实管道执行命令(回调收到 1 个参数)并复位偏移; 空行回车不派发
 */
VOID ItLosShell034(VOID)
{
    TEST_ADD_CASE("ItLosShell034", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_USE_SHELL == 1 */
