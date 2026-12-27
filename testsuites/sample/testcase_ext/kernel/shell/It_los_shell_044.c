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

#ifdef LOSCFG_SHELL

#define SHELL044_CMD "tc_parse044"
#define SHELL044_QUOTED_CMD "\"tc_parse044\""

static volatile UINT32 g_parse044Calls;

static UINT32 TestShell044Hook(UINT32 argc, const CHAR **argv)
{
    (VOID)argc;
    (VOID)argv;
    g_parse044Calls++;
    return 0;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 quotedRet;
    UINT32 nullRet;
    UINT32 quoteOnlyRet;
    UINT32 blankRet;

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    g_parse044Calls = 0;
    ret = osCmdReg(CMD_TYPE_EX, SHELL044_CMD, XARGS, TestShell044Hook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: 命令名带双引号时跳过引号, 仍能找到并执行命令 */
    quotedRet = ShellMsgParse(SHELL044_QUOTED_CMD);

    /* F-Neg: 入参为 NULL */
    nullRet = ShellMsgParse(NULL);

    /* F-Neg: 只含引号的命令行, 去掉引号后为空 */
    quoteOnlyRet = ShellMsgParse("''");

    /* F-Neg: 只含空格的命令行, 压缩后为空 */
    blankRet = ShellMsgParse(" ");

    ICUNIT_GOTO_EQUAL(quotedRet, LOS_OK, quotedRet, EXIT);
    ICUNIT_GOTO_EQUAL(g_parse044Calls, 1, g_parse044Calls, EXIT);
    ICUNIT_GOTO_EQUAL(nullRet, OS_INVALID, nullRet, EXIT);
    ICUNIT_GOTO_EQUAL(quoteOnlyRet, OS_INVALID, quoteOnlyRet, EXIT);
    ICUNIT_GOTO_EQUAL(blankRet, OS_INVALID, blankRet, EXIT);

EXIT:
#ifdef LOSCFG_CMD_UNLOAD
    ret = OsShellCmdDelete((CHAR *)SHELL044_CMD); /* 断言失败时同样删除, 不把注册的命令留给后续用例 */
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell044
 * @tc.desc     验证命令解析(ShellMsgParse)的边界输入: 命令名带双引号时跳过引号并执行;
 *              入参为 NULL、命令行只含引号、只含空格时返回 OS_INVALID 且不执行命令
 */
VOID ItLosShell044(VOID)
{
    TEST_ADD_CASE("ItLosShell044", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
