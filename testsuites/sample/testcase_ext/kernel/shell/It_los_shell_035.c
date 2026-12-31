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

#define SHELL035_CALL_WAIT_LOOPS 1000
#define SHELL035_CMD "tc_hist035"
#define SHELL035_KEY_ESC 0x1b
#define SHELL035_KEY_SEQ '['
#define SHELL035_KEY_UP 'A'
#define SHELL035_KEY_DOWN 'B'
#define SHELL035_RING_EXTRA 1
#define SHELL035_CALLS_BEFORE_RING 6

static volatile UINT32 g_hist035Calls;
static CHAR g_hist035Arg0[CMD_KEY_LEN];

static UINT32 TestShell035Hook(UINT32 argc, const CHAR **argv)
{
    g_hist035Arg0[0] = '\0';
    if ((argv != NULL) && (argc > 0) && (argv[0] != NULL)) {
        (VOID)strncpy_s(g_hist035Arg0, CMD_KEY_LEN, argv[0], CMD_KEY_LEN - 1);
    }
    g_hist035Calls++;
    return 0;
}

static VOID TestShell035Sink(const CHAR *fmt, ...)
{
    (VOID)fmt;
}

static VOID TestShell035Type(ShellCB *shellCB, const CHAR *str)
{
    UINT32 i;

    for (i = 0; str[i] != '\0'; i++) {
        ShellCmdLineParse(str[i], TestShell035Sink, shellCB);
    }
}

static VOID TestShell035ResetLine(ShellCB *shellCB)
{
    shellCB->shellBufOffset = 0;
    (VOID)memset_s(shellCB->shellBuf, SHOW_MAX_LEN, 0, SHOW_MAX_LEN);
}

static VOID TestShell035Arrow(ShellCB *shellCB, CHAR dir)
{
    ShellCmdLineParse(SHELL035_KEY_ESC, TestShell035Sink, shellCB);
    ShellCmdLineParse(SHELL035_KEY_SEQ, TestShell035Sink, shellCB);
    ShellCmdLineParse(dir, TestShell035Sink, shellCB);
}

static UINT32 TestShell035HistoryCount(ShellCB *shellCB)
{
    CmdKeyLink *cmdHistory = (CmdKeyLink *)shellCB->cmdHistoryKeyLink;
    UINT32 count;

    HISTORY_LOCK(shellCB);
    count = cmdHistory->count;
    HISTORY_UNLOCK(shellCB);
    return count;
}

static UINT32 TestShell035Submit(ShellCB *shellCB, UINT32 expectCalls, UINT32 expectCount)
{
    UINT32 loop;

    ShellCmdLineParse('\r', TestShell035Sink, shellCB);
    for (loop = 0; loop < SHELL035_CALL_WAIT_LOOPS; loop++) {
        if ((g_hist035Calls == expectCalls) && (TestShell035HistoryCount(shellCB) == expectCount) &&
            (shellCB->cmdMaskKeyLink == shellCB->cmdHistoryKeyLink)) {
            return LOS_OK;
        }
        (VOID)LOS_TaskDelay(1);
    }
    return LOS_NOK;
}

static UINT32 TestShell035Exec(ShellCB *shellCB, const CHAR *cmd, UINT32 expectCalls, UINT32 expectCount)
{
    TestShell035ResetLine(shellCB);
    TestShell035Type(shellCB, cmd);
    return TestShell035Submit(shellCB, expectCalls, expectCount);
}

static VOID TestShell035ClearHistory(ShellCB *shellCB)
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

/* Summary: OsShellInit/OsGetShellCb/OsShellCmdDelete; expects OK/3/4/..., shellCB!=NULL=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;
    CHAR argBuf[CMD_KEY_LEN] = {0};
    ShellCB *shellCB = NULL;

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    shellCB = OsGetShellCb();
    ICUNIT_ASSERT_EQUAL(shellCB != NULL, 1, 0);

    g_hist035Calls = 0;
    ret = osCmdReg(CMD_TYPE_EX, SHELL035_CMD, XARGS, TestShell035Hook);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    TestShell035ClearHistory(shellCB);
    TestShell035ResetLine(shellCB);

    TestShell035Type(shellCB, "ab");
    TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    TestShell035Arrow(shellCB, SHELL035_KEY_DOWN);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, 2, shellCB->shellBufOffset); /* 2:len("ab") */
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "ab", 0);
    ICUNIT_ASSERT_EQUAL(TestShell035HistoryCount(shellCB), 0, 0);

    ret = TestShell035Exec(shellCB, SHELL035_CMD " c1", 1, 1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = TestShell035Exec(shellCB, SHELL035_CMD " c2", 2, 2);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = TestShell035Exec(shellCB, SHELL035_CMD " c3", 3, 3);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(TestShell035HistoryCount(shellCB), 3, TestShell035HistoryCount(shellCB));

    ret = TestShell035Exec(shellCB, SHELL035_CMD " c3", 4, 3);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(TestShell035HistoryCount(shellCB), 3, TestShell035HistoryCount(shellCB));
    ICUNIT_ASSERT_EQUAL(g_hist035Calls, 4, g_hist035Calls);

    TestShell035ResetLine(shellCB);
    TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, SHELL035_CMD " c3", 0);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, (UINT32)strlen(SHELL035_CMD " c3"), shellCB->shellBufOffset);
    TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, SHELL035_CMD " c2", 0);
    TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, SHELL035_CMD " c1", 0);
    TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, SHELL035_CMD " c1", 0);

    TestShell035Arrow(shellCB, SHELL035_KEY_DOWN);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, SHELL035_CMD " c2", 0);
    TestShell035Arrow(shellCB, SHELL035_KEY_DOWN);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, SHELL035_CMD " c3", 0);
    TestShell035Arrow(shellCB, SHELL035_KEY_DOWN);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, SHELL035_CMD " c3", 0);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, (UINT32)strlen(SHELL035_CMD " c3"), shellCB->shellBufOffset);

    TestShell035ResetLine(shellCB);
    TestShell035Type(shellCB, "xy");
    TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, SHELL035_CMD " c2", 0);
    ICUNIT_ASSERT_EQUAL(shellCB->shellBufOffset, (UINT32)strlen(SHELL035_CMD " c2"), shellCB->shellBufOffset);

    ret = TestShell035Exec(shellCB, SHELL035_CMD " c3", 5, 3);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    TestShell035ResetLine(shellCB);
    TestShell035Type(shellCB, "ab");
    TestShell035Arrow(shellCB, SHELL035_KEY_DOWN);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, "ab", 0);

    TestShell035ResetLine(shellCB);
    for (loop = 0; loop < 3; loop++) {
        TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    }
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, SHELL035_CMD " c1", 0);
    ret = TestShell035Submit(shellCB, 6, 4);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_STRING_EQUAL(g_hist035Arg0, "c1", 0);
    ICUNIT_ASSERT_EQUAL(TestShell035HistoryCount(shellCB), 4, TestShell035HistoryCount(shellCB));

    TestShell035ClearHistory(shellCB);
    for (loop = 0; loop < (CMD_HISTORY_LEN + SHELL035_RING_EXTRA); loop++) {
        (VOID)snprintf_s(argBuf, CMD_KEY_LEN, CMD_KEY_LEN - 1, "%s c%02u", SHELL035_CMD, loop + 1);
        ret = TestShell035Exec(shellCB, argBuf, SHELL035_CALLS_BEFORE_RING + loop + 1,
                               ((loop + 1) < CMD_HISTORY_LEN) ? (loop + 1) : CMD_HISTORY_LEN);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    }
    ICUNIT_ASSERT_EQUAL(TestShell035HistoryCount(shellCB), CMD_HISTORY_LEN, TestShell035HistoryCount(shellCB));
    TestShell035ResetLine(shellCB);
    TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    (VOID)snprintf_s(argBuf, CMD_KEY_LEN, CMD_KEY_LEN - 1, "%s c%02u", SHELL035_CMD, CMD_HISTORY_LEN + SHELL035_RING_EXTRA);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, argBuf, 0);
    for (loop = 0; loop < (CMD_HISTORY_LEN - 1); loop++) {
        TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    }
    (VOID)snprintf_s(argBuf, CMD_KEY_LEN, CMD_KEY_LEN - 1, "%s c%02u", SHELL035_CMD, 2);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, argBuf, 0);
    TestShell035Arrow(shellCB, SHELL035_KEY_UP);
    ICUNIT_ASSERT_STRING_EQUAL(shellCB->shellBuf, argBuf, 0);

    TestShell035ClearHistory(shellCB);
    TestShell035ResetLine(shellCB);
#ifdef LOSCFG_CMD_UNLOAD
    ret = OsShellCmdDelete((CHAR *)SHELL035_CMD);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    return LOS_OK;
}

VOID ItLosShell035(VOID)
{
    TEST_ADD_CASE("ItLosShell035", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_USE_SHELL == 1 */
