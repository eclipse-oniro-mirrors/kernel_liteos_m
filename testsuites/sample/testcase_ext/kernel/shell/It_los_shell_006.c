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
#include "los_memory.h"

#if defined(LOSCFG_SHELL) && defined(LOSCFG_SHELL_LK)

#define SHELL_REG_TEST_RET_BASE 0x5A00

static volatile UINT32 g_regCalls;
static UINT32 g_lastArgc;
static CHAR g_lastArg0[CMD_KEY_LEN];
static CHAR g_lastArg1[CMD_KEY_LEN];

static VOID ShellTestKeyCpy(CHAR *dst, const CHAR *src, UINT32 size)
{
    UINT32 i;

    for (i = 0; (i + 1) < size && src[i] != '\0'; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

static UINT32 ShellRegTestHook(UINT32 argc, const CHAR **argv)
{
    g_regCalls++;
    g_lastArgc = argc;
    g_lastArg0[0] = '\0';
    g_lastArg1[0] = '\0';
    if (argv != NULL) {
        if (argv[0] != NULL) {
            ShellTestKeyCpy(g_lastArg0, argv[0], sizeof(g_lastArg0));
        }
        if (argv[1] != NULL) {
            ShellTestKeyCpy(g_lastArg1, argv[1], sizeof(g_lastArg1));
        }
    }
    return SHELL_REG_TEST_RET_BASE + argc;
}

/* Summary: OsShellInit/OsShellCmdHelp/OsShellCmdDelete; expects OK/1/SHELL_CMDREG_CMD_EX/..., g_regCalls=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    INT32 retHelp;
    CmdParsed cmdParsed;
    const CHAR *argvHelp[1] = {"help"};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    g_regCalls = 0;
    g_lastArgc = 0xFFFFFFFFU;

    ret = osCmdReg(CMD_TYPE_EX, "tc_reg006", XARGS, ShellRegTestHook);
    ICUNIT_ASSERT_EQUAL((ret == LOS_OK || ret == OS_ERRNO_SHELL_CMDREG_CMD_EXIST), 1, ret);

    ret = osCmdReg(CMD_TYPE_EX, "tc_reg006", XARGS, ShellRegTestHook);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERRNO_SHELL_CMDREG_CMD_EXIST, ret);

    ret = osCmdReg(CMD_TYPE_EX, NULL, XARGS, ShellRegTestHook);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERRNO_SHELL_CMDREG_PARA_ERROR, ret);

    ret = osCmdReg(CMD_TYPE_EX, "tc_null006", XARGS, NULL);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERRNO_SHELL_CMDREG_PARA_ERROR, ret);

    ret = osCmdReg(CMD_TYPE_BUTT, "tc_butt006", XARGS, ShellRegTestHook);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERRNO_SHELL_CMDREG_PARA_ERROR, ret);

    ret = osCmdReg(CMD_TYPE_EX, "tc0123456789abcd", XARGS, ShellRegTestHook);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERRNO_SHELL_CMDREG_PARA_ERROR, ret);

    ret = osCmdReg(CMD_TYPE_EX, "tc_para006", CMD_MAX_PARAS + 1, ShellRegTestHook);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERRNO_SHELL_CMDREG_PARA_ERROR, ret);

    ret = osCmdReg(CMD_TYPE_EX, "tc_b@d!", XARGS, ShellRegTestHook);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERRNO_SHELL_CMDREG_CMD_ERROR, ret);

    ret = osCmdReg(CMD_TYPE_EX, "123", XARGS, ShellRegTestHook);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERRNO_SHELL_CMDREG_CMD_ERROR, ret);

    (VOID)memset(&cmdParsed, 0, sizeof(cmdParsed));
    cmdParsed.cmdType = CMD_TYPE_EX;
    ShellTestKeyCpy(cmdParsed.cmdKeyword, "tc_reg006", sizeof(cmdParsed.cmdKeyword));
    cmdParsed.paramCnt = 0;
    ret = OsCmdExec(&cmdParsed, NULL);
    ICUNIT_ASSERT_EQUAL(ret, SHELL_REG_TEST_RET_BASE, ret);
    ICUNIT_ASSERT_EQUAL(g_regCalls, 1, g_regCalls);
    ICUNIT_ASSERT_EQUAL(g_lastArgc, 0, g_lastArgc);

    (VOID)memset(&cmdParsed, 0, sizeof(cmdParsed));
    cmdParsed.cmdType = CMD_TYPE_EX;
    ShellTestKeyCpy(cmdParsed.cmdKeyword, "tc_reg006", sizeof(cmdParsed.cmdKeyword));
    cmdParsed.paramArray[0] = (CHAR *)LOS_MemAlloc(m_aucSysMem0, 8); /* "hello" + '\0' */
    ICUNIT_ASSERT_EQUAL((cmdParsed.paramArray[0] != NULL), 1, LOS_NOK);
    ShellTestKeyCpy(cmdParsed.paramArray[0], "hello", 8);
    cmdParsed.paramCnt = 1;
    g_lastArgc = 0xFFFFFFFFU;
    ret = OsCmdExec(&cmdParsed, NULL);
    ICUNIT_ASSERT_EQUAL(ret, SHELL_REG_TEST_RET_BASE + 1, ret);
    ICUNIT_ASSERT_EQUAL(g_lastArgc, 1, g_lastArgc);
    ICUNIT_ASSERT_STRING_EQUAL(g_lastArg0, "hello", 0);

    (VOID)memset(&cmdParsed, 0, sizeof(cmdParsed));
    cmdParsed.cmdType = CMD_TYPE_EX;
    ShellTestKeyCpy(cmdParsed.cmdKeyword, "tc_nosuch006", sizeof(cmdParsed.cmdKeyword));
    cmdParsed.paramCnt = 0;
    ret = OsCmdExec(&cmdParsed, NULL);
    ICUNIT_ASSERT_EQUAL(ret, (UINT32)OS_ERROR, ret);

    ret = OsCmdExec(NULL, NULL);
    ICUNIT_ASSERT_EQUAL(ret, (UINT32)OS_ERROR, ret);

    retHelp = OsShellCmdHelp(0, NULL);
    ICUNIT_ASSERT_EQUAL(retHelp, 0, retHelp);

    retHelp = OsShellCmdHelp(1, argvHelp);
    ICUNIT_ASSERT_EQUAL(retHelp, (INT32)OS_ERROR, retHelp);

    ICUNIT_ASSERT_EQUAL(g_regCalls, 2, g_regCalls);

#ifdef LOSCFG_CMD_UNLOAD
    ret = OsShellCmdDelete("tc_reg006");
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    return LOS_OK;
}

VOID ItLosShell006(VOID)
{
    TEST_ADD_CASE("ItLosShell006", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_SHELL_LK */
