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
#include <stdarg.h>

#ifdef LOSCFG_SHELL

/* 用例自行注册两个前缀相同的命令, 多候选的场景不依赖各产品已有的命令及其配置 */
#define SHELL042_AMBIGUOUS_PREFIX "tc_amb042_"
#define SHELL042_CMD_A SHELL042_AMBIGUOUS_PREFIX "a"
#define SHELL042_CMD_B SHELL042_AMBIGUOUS_PREFIX "b"
#define SHELL042_AMBIGUOUS_MATCH 2
#define SHELL042_REPRINT "OHOS # " SHELL042_AMBIGUOUS_PREFIX /* 多个候选时行编辑层重绘的内容 */

static CHAR g_shell042Out[SHOW_MAX_LEN];

static UINT32 TestShell042Hook(UINT32 argc, const CHAR **argv)
{
    (VOID)argc;
    (VOID)argv;
    return 0;
}

/* 记录行编辑层最后一次回显的内容 */
static VOID TestShell042Sink(const CHAR *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    (VOID)vsnprintf_s(g_shell042Out, sizeof(g_shell042Out), sizeof(g_shell042Out) - 1, fmt, ap);
    va_end(ap);
}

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

    /* 前置: 注册两个前缀相同的测试命令 */
    ret = osCmdReg(CMD_TYPE_EX, SHELL042_CMD_A, XARGS, TestShell042Hook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = osCmdReg(CMD_TYPE_EX, SHELL042_CMD_B, XARGS, TestShell042Hook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: 行首带空格时跳过空格后再匹配命令名, 补全结果保留行首空格 */
    (VOID)strcpy_s(cmdBuf, sizeof(cmdBuf), " he");
    len = (UINT32)strlen(cmdBuf);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet, 1, tabRet, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(cmdBuf, " help", 0, EXIT);
    ICUNIT_GOTO_EQUAL(len, (UINT32)strlen(" help"), len, EXIT);

    /* F-Pos: 前缀对应多个命令时不补全, 返回候选个数, 缓冲内容不变 */
    (VOID)memset_s(cmdBuf, sizeof(cmdBuf), 0, sizeof(cmdBuf));
    (VOID)strcpy_s(cmdBuf, sizeof(cmdBuf), SHELL042_AMBIGUOUS_PREFIX);
    len = (UINT32)strlen(cmdBuf);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet, SHELL042_AMBIGUOUS_MATCH, tabRet, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(cmdBuf, SHELL042_AMBIGUOUS_PREFIX, 0, EXIT);
    ICUNIT_GOTO_EQUAL(len, (UINT32)strlen(SHELL042_AMBIGUOUS_PREFIX), len, EXIT);

    /* F-Pos: 经行编辑层按 Tab 出现多个候选时, 重绘提示符和当前输入 */
    shellCB = OsGetShellCb();
    ICUNIT_GOTO_EQUAL(shellCB != NULL, 1, 0, EXIT);
    g_shell042Out[0] = '\0';
    for (loop = 0; SHELL042_AMBIGUOUS_PREFIX[loop] != '\0'; loop++) {
        ShellCmdLineParse(SHELL042_AMBIGUOUS_PREFIX[loop], TestShell042Sink, shellCB);
    }
    ShellCmdLineParse('\t', TestShell042Sink, shellCB);
    ICUNIT_GOTO_STRING_EQUAL(g_shell042Out, SHELL042_REPRINT, 0, EXIT);

EXIT:
    /* 清理: 复位行缓冲, 删除用例注册的命令 */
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

/*
 * @tc.name     ItLosShell042
 * @tc.desc     验证 Tab 补全的命令名边界: 行首带空格时跳过空格后补全(结果保留空格);
 *              前缀对应多个命令时不补全并返回候选个数; 经行编辑层按 Tab 出现多个候选时重绘提示符
 */
VOID ItLosShell042(VOID)
{
    TEST_ADD_CASE("ItLosShell042", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
