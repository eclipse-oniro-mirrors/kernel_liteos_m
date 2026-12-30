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

#if defined(LOSCFG_SHELL) && defined(LOSCFG_SHELL_LK)

static volatile UINT32 g_exec18Calls;
static UINT32 g_exec18Argc;
static CHAR g_exec18Argv0[CMD_KEY_LEN];
static CHAR g_exec18Argv1[CMD_KEY_LEN];

static VOID ShellExec18KeyCpy(CHAR *dst, const CHAR *src, UINT32 size)
{
    UINT32 i;

    for (i = 0; (i + 1) < size && src[i] != '\0'; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

static UINT32 ShellExec18Hook(UINT32 argc, const CHAR **argv)
{
    UINT32 i;

    g_exec18Calls++;
    g_exec18Argc = argc;
    for (i = 0; i < CMD_KEY_LEN; i++) {
        g_exec18Argv0[i] = '\0';
        g_exec18Argv1[i] = '\0';
    }
    if (argv != NULL) {
        if (argv[0] != NULL) {
            ShellExec18KeyCpy(g_exec18Argv0, argv[0], sizeof(g_exec18Argv0));
        }
        if (argv[1] != NULL) {
            ShellExec18KeyCpy(g_exec18Argv1, argv[1], sizeof(g_exec18Argv1));
        }
    }
    return LOS_OK;
}

/* Summary: OsShellInit; expects OK/1, g_exec18Calls=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;

    ret = OsShellInit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = osCmdReg(CMD_TYPE_EX, "tc_exec18", XARGS, ShellExec18Hook);
    ICUNIT_GOTO_EQUAL((ret == LOS_OK || ret == OS_ERRNO_SHELL_CMDREG_CMD_EXIST), 1, ret, EXIT);

    g_exec18Calls = 0;
    g_exec18Argc = 0xFFFFFFFFU;
    ExecCmdline("\"tc_exec18\" aa");
    ICUNIT_GOTO_EQUAL(g_exec18Calls, 1, g_exec18Calls, EXIT);
    ICUNIT_GOTO_EQUAL(g_exec18Argc, 1, g_exec18Argc, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(g_exec18Argv0, "aa", 0, EXIT);

    g_exec18Calls = 0;
    g_exec18Argc = 0xFFFFFFFFU;
    ExecCmdline("tc_exec18 \"aa bb\"");
    ICUNIT_GOTO_EQUAL(g_exec18Calls, 1, g_exec18Calls, EXIT);
    ICUNIT_GOTO_EQUAL(g_exec18Argc, 1, g_exec18Argc, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(g_exec18Argv0, "aa bb", 0, EXIT);

    g_exec18Calls = 0;
    g_exec18Argc = 0xFFFFFFFFU;
    ExecCmdline("'tc_exec18' cc dd");
    ICUNIT_GOTO_EQUAL(g_exec18Calls, 1, g_exec18Calls, EXIT);
    ICUNIT_GOTO_EQUAL(g_exec18Argc, 2, g_exec18Argc, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(g_exec18Argv0, "cc", 0, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(g_exec18Argv1, "dd", 0, EXIT);

    return LOS_OK;
EXIT:
    return LOS_OK;
}

VOID ItLosShell018(VOID)
{
    TEST_ADD_CASE("ItLosShell018", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_SHELL_LK */
