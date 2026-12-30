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
#include "los_task.h"

#if (LOSCFG_USE_SHELL == 1)

#define SHELL040_CMD "tc_watch040"
#define SHELL040_ARG_MAX_LEN CMD_MAX_LEN
#define SHELL040_WAIT_LOOPS 300
#define SHELL040_WAIT_TICKS 1

static CHAR g_watch040Long[SHELL040_ARG_MAX_LEN + 2];
static volatile UINT32 g_watch040Calls;

static UINT32 TestShell040Hook(UINT32 argc, const CHAR **argv)
{
    (VOID)argc;
    (VOID)argv;
    g_watch040Calls++;
    return 0;
}

static UINT32 TestShell040WaitIdle(VOID)
{
    UINT32 loop;
    UINT32 ret;
    const CHAR *argvOver[1] = {"--over"};

    for (loop = 0; loop < SHELL040_WAIT_LOOPS; loop++) {
        ret = OsShellCmdWatch(1, argvOver); /* 1:count of parameters */
        if (ret == (UINT32)OS_ERROR) {
            return LOS_OK;
        }
        (VOID)LOS_TaskDelay(SHELL040_WAIT_TICKS);
    }
    return LOS_NOK;
}

/* Summary: OsShellInit/OsShellCmdWatch/OsShellCmdDelete; expects OK, g_watch040Calls=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 retOptMissing;
    UINT32 retArgFull;
    UINT32 retArgOverflow;
    const CHAR *argvLong[1] = {g_watch040Long};
    const CHAR *argvTitle[5] = {"-c", "1", "-n", "1", SHELL040_CMD};
    const CHAR *argvOptMissing[2] = {"-c", "x"};
    const CHAR *argvOver[1] = {"--over"};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = osCmdReg(CMD_TYPE_EX, SHELL040_CMD, XARGS, TestShell040Hook);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    g_watch040Calls = 0;

    ret = OsShellCmdWatch(5, argvTitle); /* 5:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = TestShell040WaitIdle();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_watch040Calls, 1, g_watch040Calls, EXIT);

    (VOID)memset_s(g_watch040Long, sizeof(g_watch040Long), 'a', SHELL040_ARG_MAX_LEN - 1);
    retArgFull = OsShellCmdWatch(1, argvLong); /* 1:count of parameters */

    (VOID)memset_s(g_watch040Long, sizeof(g_watch040Long), 'a', SHELL040_ARG_MAX_LEN);
    retArgOverflow = OsShellCmdWatch(1, argvLong); /* 1:count of parameters */

    retOptMissing = OsShellCmdWatch(2, argvOptMissing); /* 2:count of parameters */

    ICUNIT_GOTO_EQUAL(retArgFull, (UINT32)OS_ERROR, retArgFull, EXIT);
    ICUNIT_GOTO_EQUAL(retArgOverflow, (UINT32)OS_ERROR, retArgOverflow, EXIT);
    ICUNIT_GOTO_EQUAL(retOptMissing, (UINT32)OS_ERROR, retOptMissing, EXIT);

    ret = TestShell040WaitIdle();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    (VOID)OsShellCmdWatch(1, argvOver); /* 1:count of parameters */
    (VOID)TestShell040WaitIdle();
#ifdef LOSCFG_CMD_UNLOAD
    ret = OsShellCmdDelete((CHAR *)SHELL040_CMD);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    return LOS_OK;
}

VOID ItLosShell040(VOID)
{
    TEST_ADD_CASE("ItLosShell040", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_USE_SHELL == 1 */
