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

#ifdef LOSCFG_SHELL

#define SHELL033_HOOK_RET 0x3300

static volatile UINT32 g_entry033Calls;
static UINT32 g_entry033Argc;
static CHAR g_entry033Arg0[CMD_KEY_LEN];

static UINT32 TestShell033Hook(UINT32 argc, const CHAR **argv)
{
    g_entry033Calls++;
    g_entry033Argc = argc;
    g_entry033Arg0[0] = '\0';
    if ((argv != NULL) && (argc > 0) && (argv[0] != NULL)) {
        (VOID)strncpy_s(g_entry033Arg0, CMD_KEY_LEN, argv[0], CMD_KEY_LEN - 1);
    }
    return SHELL033_HOOK_RET;
}

/* 使用者视角: 外部模块在自己的源文件里用 SHELLCMD_ENTRY 静态注册命令, 无需改动 shcmd.c */
SHELLCMD_ENTRY(tc_entry033_shellcmd, CMD_TYPE_EX, "tc_ent033", XARGS, TestShell033Hook);

static CmdItemNode *TestShell033FindItem(const CHAR *cmdKey)
{
    CmdItemNode *curCmdItem = NULL;
    CmdModInfo *cmdInfo = OsCmdInfoGet();
    UINT32 len = (UINT32)strlen(cmdKey);

    LOS_DL_LIST_FOR_EACH_ENTRY(curCmdItem, &cmdInfo->cmdList.list, CmdItemNode, list) {
        if ((len == strlen(curCmdItem->cmd->cmdKey)) &&
            (strncmp(curCmdItem->cmd->cmdKey, cmdKey, len) == 0)) {
            return curCmdItem;
        }
    }
    return NULL;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    INT32 tabRet;
    CmdItemNode *item = NULL;
    CHAR cmdBuf[CMD_MAX_PATH] = {0};
    UINT32 len;

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    g_entry033Calls = 0;
    g_entry033Argc = 0xFFFFFFFF;
    g_entry033Arg0[0] = '\0';

    /* F-Pos: 段表项被注册进命令表, 且指向本文件定义的 CmdItem(经链接段表而非运行期注册) */
    item = TestShell033FindItem("tc_ent033");
    ICUNIT_ASSERT_EQUAL(item != NULL, 1, 0);
    ICUNIT_ASSERT_EQUAL(item->cmd == &tc_entry033_shellcmd, 1, 0);
    ICUNIT_ASSERT_EQUAL(item->cmd->cmdType, CMD_TYPE_EX, item->cmd->cmdType);
    ICUNIT_ASSERT_EQUAL(item->cmd->paraNum, XARGS, item->cmd->paraNum);
    ICUNIT_ASSERT_EQUAL(item->cmd->cmdHook == TestShell033Hook, 1, 0);

    /* F-Pos: 该 CmdItem 位于段表 begin/finish 标记之间, 即 OsShellSysCmdRegister 的遍历范围覆盖到它 */
    ICUNIT_ASSERT_EQUAL(((UINTPTR)item->cmd >= (UINTPTR)&g_shellcmdBegin) &&
                        ((UINTPTR)item->cmd < (UINTPTR)&g_shellcmdEnd), 1, 0);

    /* F-Pos: 经 ExecCmdline 调用, 回调收到 1 个参数(EX 型: argv[0] 起为实际参数) */
    ExecCmdline("tc_ent033 hello");
    ICUNIT_ASSERT_EQUAL(g_entry033Calls, 1, g_entry033Calls);
    ICUNIT_ASSERT_EQUAL(g_entry033Argc, 1, g_entry033Argc);
    ICUNIT_ASSERT_STRING_EQUAL(g_entry033Arg0, "hello", 0);

    /* F-Pos: 经 ShellMsgParse 调用, 无参数 */
    ret = ShellMsgParse("tc_ent033");
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(g_entry033Calls, 2, g_entry033Calls);
    ICUNIT_ASSERT_EQUAL(g_entry033Argc, 0, g_entry033Argc);

    /* F-Pos: Tab 补全能按前缀补出该命令名 */
    (VOID)strcpy_s(cmdBuf, CMD_MAX_PATH, "tc_ent0");
    len = (UINT32)strlen(cmdBuf);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_ASSERT_EQUAL(tabRet, 1, tabRet);
    ICUNIT_ASSERT_STRING_EQUAL(cmdBuf, "tc_ent033", 0);
    ICUNIT_ASSERT_EQUAL(len, (UINT32)strlen("tc_ent033"), len);

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell033
 * @tc.desc     验证 SHELLCMD_ENTRY 的使用者视角: 外部源文件用 SHELLCMD_ENTRY 静态注册的命令
 *              出现在命令表中且指向本文件的 CmdItem(位于段表 begin/finish 之间);
 *              可经 ExecCmdline 调用(回调收到 1 个参数)与 ShellMsgParse 调用(无参数);
 *              Tab 补全按前缀 tc_ent0 补出完整命令名
 */
VOID ItLosShell033(VOID)
{
    TEST_ADD_CASE("ItLosShell033", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
