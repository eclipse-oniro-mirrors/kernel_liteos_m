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

#if defined(LOSCFG_SHELL) && defined(LOSCFG_FS_VFS)

/* Summary: OsShellCmdLs/OsShellCmdCat/OsShellCmdMkdir/OsShellCmdPwd(2); expects OK/-1/"/". */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    const CHAR *argvLs2[2] = {"/littlefs", "extra"};
    const CHAR *argvDbl[1] = {"//x"};
    const CHAR *argvMiss[1] = {"/littlefs/nonexist_dir_011"};
    const CHAR *argvMissSub[1] = {"/littlefs/nonexist_dir_011/sub"};
    const CHAR *argvMissFile[1] = {"/littlefs/nonexist_dir_011/f"};
    const CHAR *argv2[2] = {"p", "q"};
    const CHAR *argvRm3[3] = {"-r", "-R", "x"};
    const CHAR *argvRmBadOpt[2] = {"-x", "/d"};
    const CHAR *argvRmR[2] = {"-r", "//x"};
    const CHAR *argvCpSrcDbl[2] = {"//x", "/d"};
    const CHAR *argvCpSrcSlash[2] = {"abc/", "/d"};
    const CHAR *argvCpDstDbl[2] = {"/littlefs/a", "//x"};
    const CHAR *argvNull[1] = {NULL};
    static CHAR longPath[300];
    const CHAR *argvLong[1] = {NULL};

    ret = OsShellCmdLs(2, argvLs2);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdLs(1, argvDbl);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdLs(1, argvMiss);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdCat(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = OsShellCmdCat(2, argv2);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdCat(1, argvDbl);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdCat(1, argvMissFile);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdMkdir(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = OsShellCmdMkdir(2, argv2);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdMkdir(1, argvDbl);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdMkdir(1, argvMissSub);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdPwd(1, argv2);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdPwd(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdTouch(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = OsShellCmdTouch(2, argv2);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdTouch(1, argvDbl);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdTouch(1, argvMissFile);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdCp(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ret = OsShellCmdCp(1, argvMiss);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdCp(2, argvCpSrcDbl);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdCp(2, argvCpSrcSlash);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdCp(2, argvCpDstDbl);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdRm(3, argvRm3);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdRm(2, argvRmBadOpt);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdRm(2, argvRmR);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdRm(1, argvDbl);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdRm(1, argvMissFile);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdRmdir(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdRmdir(1, argvDbl);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = OsShellCmdRmdir(1, argvMiss);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdCd(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_STRING_EQUAL(OsShellGetWorkingDirectory(), "/", 0);

    ret = OsShellCmdCd(1, argvNull);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_STRING_EQUAL(OsShellGetWorkingDirectory(), "/", 0);

    (VOID)memset_s(longPath, sizeof(longPath), 'p', sizeof(longPath) - 1);
    longPath[sizeof(longPath) - 1] = '\0';
    argvLong[0] = longPath;
    ret = OsShellCmdCd(1, argvLong);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_STRING_EQUAL(OsShellGetWorkingDirectory(), "/", 0);

    ret = OsShellCmdCd(1, argvDbl);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_STRING_EQUAL(OsShellGetWorkingDirectory(), "/", 0);

    ret = OsShellCmdCd(1, argvMiss);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_STRING_EQUAL(OsShellGetWorkingDirectory(), "/", 0);

    return LOS_OK;
}

VOID ItLosShell011(VOID)
{
    TEST_ADD_CASE("ItLosShell011", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_FS_VFS */
