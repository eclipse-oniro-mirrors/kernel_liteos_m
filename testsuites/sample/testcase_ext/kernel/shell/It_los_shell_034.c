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
    g_line034Calls++;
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

/* Summary: OsShellInit/OsGetShellCb/OsShellCmdDelete; expects OK, shellCB!=NULL=1. */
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

    TestShell034ClearHistory(shellCB);
    TestShell034ResetLine(shellCB);
    (VOID)strcpy_s(savedDir, PATH_MAX, shellCB->shellWorkingDirectory);

    TestShell034Type(shellCB, "help");
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 4, shellCB->shellBufOffset); /* 4:len("help") */
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "help", 0);

    ShellCmdLineParse('\b', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 3, shellCB->shellBufOffset); /* 3:len("hel") */
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "hel", 0);
    ShellCmdLineParse(0x7F, TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 2, shellCB->shellBufOffset); /* 2:len("he") */
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "he", 0);

    ShellCmdLineParse('\b', TestShell034Sink, shellCB);
    ShellCmdLineParse('\b', TestShell034Sink, shellCB);
    ShellCmdLineParse('\b', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 0, shellCB->shellBufOffset);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "", 0);

    ShellCmdLineParse('\n', TestShell034Sink, shellCB);
    ShellCmdLineParse('\0', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 0, shellCB->shellBufOffset);

    TestShell034Type(shellCB, "hel");
    ShellCmdLineParse('\t', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 4, shellCB->shellBufOffset);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "help", 0);

    ShellCmdLineParse(SHELL034_KEY_ESC, TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellKeyType != 0, 1, shellCB->shellKeyType);
    ShellCmdLineParse(SHELL034_KEY_SEQ, TestShell034Sink, shellCB);
    ShellCmdLineParse('A', TestShell034Sink, shellCB);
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

    TestShell034ResetLine(shellCB);
    for (loop = 0; loop < (SHOW_MAX_LEN + 16); loop++) {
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

    TestShell034ResetLine(shellCB);
    TestShell034Type(shellCB, SHELL034_CMD " a1");
    ShellCmdLineParse('\r', TestShell034Sink, shellCB);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 0, shellCB->shellBufOffset);
    ret = TestShell034WaitCalls(1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(g_line034Calls, 1, g_line034Calls);
    ICUNIT_ASSERT_EQUAL(g_line034Argc, 1, g_line034Argc);
    ICUNIT_ASSERT_STRING_EQUAL(g_line034Arg0, "a1", 0);

    ShellCmdLineParse('\r', TestShell034Sink, shellCB);
    (VOID)LOS_TaskDelay(SHELL034_WAIT_TICKS);
    ICUNIT_ASSERT_EQUAL(g_line034Calls, 1, g_line034Calls);

    TestShell034ClearHistory(shellCB);
    TestShell034ResetLine(shellCB);
#ifdef LOSCFG_CMD_UNLOAD
    ret = OsShellCmdDelete((CHAR *)SHELL034_CMD);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    return LOS_OK;
}

VOID ItLosShell034(VOID)
{
    TEST_ADD_CASE("ItLosShell034", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_USE_SHELL == 1 */
