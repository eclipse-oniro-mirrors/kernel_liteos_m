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
#include <stdarg.h>

#ifdef LOSCFG_SHELL

#define SHELL042_AMBIGUOUS_PREFIX "tc_amb042_"
#define SHELL042_CMD_A SHELL042_AMBIGUOUS_PREFIX "a"
#define SHELL042_CMD_B SHELL042_AMBIGUOUS_PREFIX "b"
#define SHELL042_AMBIGUOUS_MATCH 2
#define SHELL042_REPRINT "OHOS # " SHELL042_AMBIGUOUS_PREFIX

static CHAR g_shell042Out[SHOW_MAX_LEN];

static UINT32 TestShell042Hook(UINT32 argc, const CHAR **argv)
{
    (VOID)argc;
    (VOID)argv;
    return 0;
}

static VOID TestShell042Sink(const CHAR *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    (VOID)vsnprintf_s(g_shell042Out, sizeof(g_shell042Out), sizeof(g_shell042Out) - 1, fmt, ap);
    va_end(ap);
}

/* Summary: OsShellInit/OsGetShellCb/OsShellCmdDelete; expects OK, tabRet=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    INT32 tabRet;
    UINT32 len;
    UINT32 loop;
    CHAR cmdBuf[SHOW_MAX_LEN] = {0};
    ShellCB *shellCB = NULL;

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = osCmdReg(CMD_TYPE_EX, SHELL042_CMD_A, XARGS, TestShell042Hook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = osCmdReg(CMD_TYPE_EX, SHELL042_CMD_B, XARGS, TestShell042Hook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    (VOID)strcpy_s(cmdBuf, sizeof(cmdBuf), " he");
    len = (UINT32)strlen(cmdBuf);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet, 1, tabRet, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(cmdBuf, " help", 0, EXIT);
    ICUNIT_GOTO_EQUAL(len, (UINT32)strlen(" help"), len, EXIT);

    (VOID)memset_s(cmdBuf, sizeof(cmdBuf), 0, sizeof(cmdBuf));
    (VOID)strcpy_s(cmdBuf, sizeof(cmdBuf), SHELL042_AMBIGUOUS_PREFIX);
    len = (UINT32)strlen(cmdBuf);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet, SHELL042_AMBIGUOUS_MATCH, tabRet, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(cmdBuf, SHELL042_AMBIGUOUS_PREFIX, 0, EXIT);
    ICUNIT_GOTO_EQUAL(len, (UINT32)strlen(SHELL042_AMBIGUOUS_PREFIX), len, EXIT);

    shellCB = OsGetShellCb();
    ICUNIT_GOTO_EQUAL(shellCB != NULL, 1, 0, EXIT);
    g_shell042Out[0] = '\0';
    for (loop = 0; SHELL042_AMBIGUOUS_PREFIX[loop] != '\0'; loop++) {
        ShellCmdLineParse(SHELL042_AMBIGUOUS_PREFIX[loop], TestShell042Sink, shellCB);
    }
    ShellCmdLineParse('\t', TestShell042Sink, shellCB);
    ICUNIT_GOTO_STRING_EQUAL(g_shell042Out, SHELL042_REPRINT, 0, EXIT);

EXIT:
    shellCB = OsGetShellCb();
    if (shellCB != NULL) {
        shellCB->shellBufOffset = 0;
        (VOID)memset_s(shellCB->shellBuf, SHOW_MAX_LEN, 0, SHOW_MAX_LEN);
    }
#ifdef LOSCFG_CMD_UNLOAD
    (VOID)OsShellCmdDelete((CHAR *)SHELL042_CMD_A);
    (VOID)OsShellCmdDelete((CHAR *)SHELL042_CMD_B);
#endif

    return LOS_OK;
}

VOID ItLosShell042(VOID)
{
    TEST_ADD_CASE("ItLosShell042", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
