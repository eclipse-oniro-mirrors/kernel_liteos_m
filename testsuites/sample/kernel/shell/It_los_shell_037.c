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
#include "los_task.h"

#if (LOSCFG_USE_SHELL == 1)

#define SHELL037_CMD "tc_watch037"
#define SHELL037_POLL_TICKS 5
#define SHELL037_POLL_LOOPS 400 /* 轮询上限 2000 tick */
#define SHELL037_INTERVAL_SEC 1
#define SHELL037_RUN_COUNT 3

static volatile UINT32 g_watch037Calls;

static UINT32 TestShell037Hook(UINT32 argc, const CHAR **argv)
{
    (VOID)argc;
    (VOID)argv;
    g_watch037Calls++;
    return 0;
}

static UINT32 TestShell037WaitCalls(UINT32 expect)
{
    UINT32 loop;

    for (loop = 0; loop < SHELL037_POLL_LOOPS; loop++) {
        if (g_watch037Calls >= expect) {
            return LOS_OK;
        }
        (VOID)LOS_TaskDelay(SHELL037_POLL_TICKS);
    }
    return LOS_NOK;
}

/* 等待超过一个 watch 周期, 让 watch 任务走完当前周期并完成收尾 */
static VOID TestShell037WaitInterval(VOID)
{
    (VOID)LOS_TaskDelay(LOSCFG_BASE_CORE_TICK_PER_SECOND * SHELL037_INTERVAL_SEC + SHELL037_POLL_TICKS * 4);
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 callsBefore;
    const CHAR *argvOver[1] = {"--over"};
    const CHAR *argvCounted[6] = {"-t", "-c", "3", "-n", "1", SHELL037_CMD};
    const CHAR *argvLong[4] = {"-t", "-n", "1", SHELL037_CMD};
    const CHAR *argvBadInterval[3] = {"-n", "0", SHELL037_CMD};
    const CHAR *argvBadCount[3] = {"-c", "0", SHELL037_CMD};
    const CHAR *argvBadOption[2] = {"-x", SHELL037_CMD};
    const CHAR *argvBadNumber[3] = {"-n", "abc", SHELL037_CMD};
    const CHAR *argvNoCmd[1] = {"-t"};
    const CHAR *argvNoVal[2] = {"-n"};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    g_watch037Calls = 0;
    ret = osCmdReg(CMD_TYPE_EX, SHELL037_CMD, XARGS, TestShell037Hook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: -c 3 -n 1 的 watch 真实执行 3 次后自行结束 */
    ret = OsShellCmdWatch(6, argvCounted); /* 6:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = TestShell037WaitCalls(SHELL037_RUN_COUNT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestShell037WaitInterval();
    ICUNIT_GOTO_EQUAL(g_watch037Calls, SHELL037_RUN_COUNT, g_watch037Calls, EXIT);

    /* F-Pos: 结束后状态复位: 无运行中的 watch, --over 返回 OS_ERROR */
    ret = OsShellCmdWatch(1, argvOver); /* 1:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);

    /* F-Pos: 默认计数下 watch 持续运行; 运行期间不能再启动第二个; --over 将其停止 */
    callsBefore = g_watch037Calls;
    ret = OsShellCmdWatch(4, argvLong); /* 4:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = TestShell037WaitCalls(callsBefore + 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsShellCmdWatch(6, argvCounted); /* 6:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);
    ret = OsShellCmdWatch(1, argvOver); /* 1:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    callsBefore = g_watch037Calls;
    TestShell037WaitInterval();
    ICUNIT_GOTO_EQUAL(g_watch037Calls, callsBefore, g_watch037Calls, EXIT);
    ret = OsShellCmdWatch(1, argvOver); /* 1:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);

    /* F-Inv: 非法选项: 间隔为 0 / 计数为 0 / 未知选项 / 选项值非数字 / 只有选项没有命令 / 选项缺值 */
    ret = OsShellCmdWatch(3, argvBadInterval); /* 3:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);
    ret = OsShellCmdWatch(3, argvBadCount); /* 3:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);
    ret = OsShellCmdWatch(2, argvBadOption); /* 2:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);
    ret = OsShellCmdWatch(3, argvBadNumber); /* 3:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);
    ret = OsShellCmdWatch(1, argvNoCmd); /* 1:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);
    ret = OsShellCmdWatch(2, argvNoVal); /* 2:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);

    /* F-Pos: 非法选项不残留状态, 之后仍可正常启动并停止 */
    callsBefore = g_watch037Calls;
    ret = OsShellCmdWatch(4, argvLong); /* 4:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = TestShell037WaitCalls(callsBefore + 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsShellCmdWatch(1, argvOver); /* 1:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    TestShell037WaitInterval();
    ret = OsShellCmdWatch(1, argvOver); /* 1:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);

EXIT:
    /* 兜底: 断言失败时停止仍在运行的 watch 任务(没有 watch 运行时返回 OS_ERROR, 无副作用) */
    (VOID)OsShellCmdWatch(1, argvOver); /* 1:count of parameters */
#ifdef LOSCFG_CMD_UNLOAD
    ret = OsShellCmdDelete((CHAR *)SHELL037_CMD);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell037
 * @tc.desc     验证 watch 命令生命周期: -c 3 -n 1 的 watch 真实执行 3 次后自行结束,
 *              结束后 --over 返回 OS_ERROR; 默认计数下持续运行, 运行期间不能启动第二个,
 *              --over 停止后不再执行; 间隔为 0/计数为 0/未知选项/选项值非数字/缺命令/缺选项值
 *              均返回 OS_ERROR 且不残留状态
 */
VOID ItLosShell037(VOID)
{
    TEST_ADD_CASE("ItLosShell037", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_USE_SHELL == 1 */
