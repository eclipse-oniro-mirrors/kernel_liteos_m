/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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


#include <stdio.h>

#include "It_los_shell.h"
#include "shmsg.h"

#if defined(LOSCFG_SHELL) && defined(LOSCFG_SHELL_LK)

static volatile UINT32 g_execCalls;
static volatile UINT32 g_execStdCalls;
static UINT32 g_execArgc;
static CHAR g_execArg0[CMD_KEY_LEN];
static CHAR g_execArg1[CMD_KEY_LEN];
static UINT32 g_execStdArgc;
static CHAR g_execStdArg0[CMD_KEY_LEN];
static CHAR g_execStdArg1[CMD_KEY_LEN];

static VOID ShellTestArgCpy(CHAR *dst, const CHAR *src, UINT32 size)
{
    UINT32 i;

    for (i = 0; (i + 1) < size && src[i] != '\0'; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

static UINT32 ShellExecTestHook(UINT32 argc, const CHAR **argv)
{
    g_execCalls++;
    g_execArgc = argc;
    g_execArg0[0] = '\0';
    g_execArg1[0] = '\0';
    if (argv != NULL) {
        if (argv[0] != NULL) {
            ShellTestArgCpy(g_execArg0, argv[0], sizeof(g_execArg0));
        }
        if (argv[1] != NULL) {
            ShellTestArgCpy(g_execArg1, argv[1], sizeof(g_execArg1));
        }
    }
    return LOS_OK;
}

static UINT32 ShellExecStdTestHook(UINT32 argc, const CHAR **argv)
{
    g_execStdCalls++;
    g_execStdArgc = argc;
    g_execStdArg0[0] = '\0';
    g_execStdArg1[0] = '\0';
    if (argv != NULL) {
        if (argv[0] != NULL) {
            ShellTestArgCpy(g_execStdArg0, argv[0], sizeof(g_execStdArg0));
        }
        if (argv[1] != NULL) {
            ShellTestArgCpy(g_execStdArg1, argv[1], sizeof(g_execStdArg1));
        }
    }
    return LOS_OK;
}

/* Summary: OsShellInit(g_shellSourceFlag ); expects OK/1, g_execCalls=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;

#define S7_SNAP(tag) PRINTK("[S7Leak] %s used=%u\n", (tag), LOS_MemTotalUsedGet(m_aucSysMem0))

    S7_SNAP("pre-init");
    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    S7_SNAP("post-init");

    g_execCalls = 0;
    g_execStdCalls = 0;

    ret = osCmdReg(CMD_TYPE_EX, "tc_exec7", XARGS, ShellExecTestHook);
    ICUNIT_ASSERT_EQUAL((ret == LOS_OK || ret == OS_ERRNO_SHELL_CMDREG_CMD_EXIST), 1, ret);
    ret = osCmdReg(CMD_TYPE_STD, "tc_execs7", XARGS, ShellExecStdTestHook);
    ICUNIT_ASSERT_EQUAL((ret == LOS_OK || ret == OS_ERRNO_SHELL_CMDREG_CMD_EXIST), 1, ret);
    S7_SNAP("post-reg");

    ExecCmdline("tc_exec7");
    S7_SNAP("post-exec1");
    ICUNIT_ASSERT_EQUAL(g_execCalls, 1, g_execCalls);
    ICUNIT_ASSERT_EQUAL(g_execArgc, 0, g_execArgc);

    ExecCmdline("tc_exec7 aa bb");
    ICUNIT_ASSERT_EQUAL(g_execCalls, 2, g_execCalls);
    ICUNIT_ASSERT_EQUAL(g_execArgc, 2, g_execArgc);
    ICUNIT_ASSERT_STRING_EQUAL(g_execArg0, "aa", 0);
    ICUNIT_ASSERT_STRING_EQUAL(g_execArg1, "bb", 0);

    ExecCmdline("   tc_exec7    cc ");
    ICUNIT_ASSERT_EQUAL(g_execCalls, 3, g_execCalls);
    ICUNIT_ASSERT_EQUAL(g_execArgc, 1, g_execArgc);
    ICUNIT_ASSERT_STRING_EQUAL(g_execArg0, "cc", 0);

    ExecCmdline("tc_execs7 zz");
    S7_SNAP("post-exec-std");
    ICUNIT_ASSERT_EQUAL(g_execStdCalls, 1, g_execStdCalls);
    ICUNIT_ASSERT_EQUAL(g_execStdArgc, 2, g_execStdArgc);
    ICUNIT_ASSERT_STRING_EQUAL(g_execStdArg0, "tc_execs7", 0);
    ICUNIT_ASSERT_STRING_EQUAL(g_execStdArg1, "zz", 0);

    ExecCmdline("tc_nosuch7");
    ICUNIT_ASSERT_EQUAL(g_execCalls, 3, g_execCalls);
    ICUNIT_ASSERT_EQUAL(g_execStdCalls, 1, g_execStdCalls);

    ExecCmdline("");
    ICUNIT_ASSERT_EQUAL(g_execCalls, 3, g_execCalls);

    ExecCmdline("   ");
    ICUNIT_ASSERT_EQUAL(g_execCalls, 3, g_execCalls);

    ExecCmdline(NULL);
    ICUNIT_ASSERT_EQUAL(g_execCalls, 3, g_execCalls);

    return LOS_OK;
}

VOID ItLosShell007(VOID)
{
    TEST_ADD_CASE("ItLosShell007", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_SHELL_LK */
