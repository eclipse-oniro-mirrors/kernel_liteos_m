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

#if defined(LOSCFG_SHELL) && defined(LOSCFG_SHELL_DMESG)

#define DMESG019_BUF_SIZE   (8 * 1024)
#define DMESG019_OVER_BIG   (DMESG019_BUF_SIZE + 1024)
#define DMESG019_MID        1024

static CHAR g_dmesg019Big[DMESG019_OVER_BIG];
static CHAR g_dmesg019Mid[DMESG019_MID];

/* Summary: OsShellCmdDmesg(1); expects OK/-1/(INT32)LOS_NOK. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    const CHAR *argvShow[1] = {"dmesg"};
    const CHAR *argvC[2] = {"dmesg", "-c"};
    const CHAR *argvCC[2] = {"dmesg", "-C"};
    const CHAR *argvD[2] = {"dmesg", "-D"};
    const CHAR *argvE[2] = {"dmesg", "-E"};
    const CHAR *argvL[2] = {"dmesg", "-L"};
    const CHAR *argvU[2] = {"dmesg", "-U"};
    const CHAR *argvLvOk[3] = {"dmesg", "-l", "3"};
    const CHAR *argvLvOver[3] = {"dmesg", "-l", "9"};
    const CHAR *argvLvNan[3] = {"dmesg", "-l", "abc"};
    const CHAR *argvSzOver[3] = {"dmesg", "-s", "4294967295"};
    const CHAR *argvSzHalf[3] = {"dmesg", "-s", "4096"};
    const CHAR *argvSzDef[3] = {"dmesg", "-s", "8192"};
    const CHAR *argvFile[3] = {"dmesg", ">", "/no_such_dir_019/f"};
    const CHAR *argvBadOpt[2] = {"dmesg", "-x"};
    const CHAR *argvTooMany[4] = {"dmesg", "-x", "y", "z"};

    (VOID)memset_s(g_dmesg019Mid, sizeof(g_dmesg019Mid), 'M', sizeof(g_dmesg019Mid));
    (VOID)LOS_DmesgClear();
    ret = (INT32)OsLogMemcpyRecord(g_dmesg019Mid, DMESG019_MID);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdDmesg(1, argvShow);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdDmesg(2, argvC);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdDmesg(2, argvCC);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdDmesg(2, argvD);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsShellCmdDmesg(2, argvE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdDmesg(2, argvL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsShellCmdDmesg(2, argvU);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdDmesg(3, argvLvOk);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdDmesg(3, argvLvOver);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdDmesg(3, argvLvNan);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdDmesg(3, argvSzOver);
    ICUNIT_GOTO_EQUAL(ret, (INT32)LOS_NOK, ret, EXIT);

    (VOID)memset_s(g_dmesg019Big, sizeof(g_dmesg019Big), 'B', sizeof(g_dmesg019Big));
    ret = (INT32)OsLogMemcpyRecord(g_dmesg019Big, DMESG019_BUF_SIZE - DMESG019_MID);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = (INT32)OsLogMemcpyRecord(g_dmesg019Mid, DMESG019_MID);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdDmesg(3, argvSzHalf);
    if (ret != LOS_OK) {
        goto EXIT;
    }

    ret = OsShellCmdDmesg(3, argvSzDef);
    if (ret != LOS_OK) {
        goto EXIT;
    }

    ret = (INT32)OsLogMemcpyRecord(g_dmesg019Big, DMESG019_OVER_BIG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = (INT32)OsLogMemcpyRecord(g_dmesg019Mid, DMESG019_MID);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsLogMemcpyRecord(NULL, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdDmesg(3, argvFile);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdDmesg(2, argvBadOpt);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdDmesg(4, argvTooMany);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    (VOID)LOS_DmesgClear();
    (VOID)LOS_DmesgLvSet(2);
    return LOS_OK;
EXIT:
    (VOID)LOS_DmesgClear();
    (VOID)LOS_DmesgLvSet(2);
    return LOS_OK;
}

VOID ItLosShell019(VOID)
{
    TEST_ADD_CASE("ItLosShell019", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_SHELL_DMESG */
