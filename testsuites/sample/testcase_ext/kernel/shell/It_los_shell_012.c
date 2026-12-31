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
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#if defined(LOSCFG_SHELL) && defined(LOSCFG_FS_LITTLEFS)

#define TC12_DIR   "/littlefs/tc12"
#define TC12_FILE  "/littlefs/tc12/f1.txt"

/* Summary: OsShellCmdLs/OsShellCmdCd/OsShellGetWorkingDirectory/OsShellCmdPwd(1); expects OK/5/TC12_DIR/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    const CHAR *argvDir[1] = {TC12_DIR};
    const CHAR *argvDirSlash[1] = {TC12_DIR "/"};
    const CHAR *argvFile[1] = {TC12_FILE};
    const CHAR *argvUp[1] = {".."};
    const CHAR *argvDot[1] = {TC12_DIR "/."};
    const CHAR *argvDotDot[1] = {TC12_DIR "/.."};
    const CHAR *argvRoot[1] = {"/"};

    ret = mkdir(TC12_DIR, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open(TC12_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "HELLO", 5); /* 5, sizeof "HELLO" */
    ICUNIT_GOTO_EQUAL(ret, 5, ret, EXIT);
    (VOID)close(fd);
    fd = -1;

    ret = OsShellCmdLs(1, argvDir);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = OsShellCmdLs(1, argvDirSlash);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = OsShellCmdLs(0, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = OsShellCmdCd(1, argvDir);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(OsShellGetWorkingDirectory(), TC12_DIR, 0, EXIT);

    ret = OsShellCmdPwd(0, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = OsShellCmdLs(0, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = OsShellCmdCd(1, argvFile);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(OsShellGetWorkingDirectory(), TC12_DIR, 0, EXIT);

    ret = OsShellCmdCd(1, argvUp);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(OsShellGetWorkingDirectory(), "/littlefs", 0, EXIT);

    ret = OsShellCmdCd(1, argvDot);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(OsShellGetWorkingDirectory(), TC12_DIR, 0, EXIT);

    ret = OsShellCmdCd(1, argvDotDot);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(OsShellGetWorkingDirectory(), "/littlefs", 0, EXIT);

    /* cd back to root "/" must succeed even though root is not a mount point */
    ret = OsShellCmdCd(1, argvRoot);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(OsShellGetWorkingDirectory(), "/", 0, EXIT);

    /* From root, an absolute path must still resolve */
    ret = OsShellCmdCd(1, argvDir);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(OsShellGetWorkingDirectory(), TC12_DIR, 0, EXIT);

EXIT:
    if (fd >= 0) {
        (VOID)close(fd);
    }
    (VOID)OsShellCmdCd(0, NULL);
    (VOID)unlink(TC12_FILE);
    (VOID)rmdir(TC12_DIR);
    return LOS_OK;
}

/*
 * @tc.name     ItLosShell012
 * @tc.desc     ls/cd/pwd success paths: sub-directory enumeration, stat on a
 *              directory, plain ls, cd forward and backward ("/." "/.." ".."),
 *              cd to a regular file keeping the cwd, cd back to root "/" and
 *              then an absolute path, and pwd without arguments.
 *              Requires the /littlefs mount; the case is self-contained.
 */
VOID ItLosShell012(VOID)
{
    TEST_ADD_CASE("ItLosShell012", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_FS_LITTLEFS */
