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

#define TC13_DIR    "/littlefs/tc13"
#define TC13_NEWF   "/littlefs/tc13/newf"
#define TC13_BIG    "/littlefs/tc13/big.txt"
#define TC13_NOF    "/littlefs/tc13/nodir/f"
#define CAT_TEST_LEN 600

/* Summary: OsShellCmdMkdir/OsShellCmdTouch/OsShellCmdCat(1); expects OK/1/-1/..., st.st_size=0. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    struct stat st = {0};
    static CHAR bigBuf[CAT_TEST_LEN];
    const CHAR *argvDir[1] = {TC13_DIR};
    const CHAR *argvNewf[1] = {TC13_NEWF};
    const CHAR *argvBig[1] = {TC13_BIG};
    const CHAR *argvNoF[1] = {TC13_NOF};

    ret = OsShellCmdMkdir(1, argvDir);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat(TC13_DIR, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(S_ISDIR(st.st_mode), 1, 0, EXIT);

    ret = OsShellCmdMkdir(1, argvDir);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = OsShellCmdTouch(1, argvNewf);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = stat(TC13_NEWF, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(S_ISREG(st.st_mode), 1, 0, EXIT);
    ICUNIT_GOTO_EQUAL(st.st_size, 0, st.st_size, EXIT);

    ret = OsShellCmdTouch(1, argvNewf);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = OsShellCmdTouch(1, argvNoF);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdCat(1, argvNewf);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    fd = open(TC13_BIG, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (VOID)memset_s(bigBuf, sizeof(bigBuf), 'B', sizeof(bigBuf));
    ret = write(fd, bigBuf, sizeof(bigBuf));
    ICUNIT_GOTO_EQUAL(ret, sizeof(bigBuf), ret, EXIT);
    (VOID)close(fd);
    fd = -1;

    ret = OsShellCmdCat(1, argvBig);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = OsShellCmdCat(1, argvNoF);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

EXIT:
    if (fd >= 0) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC13_BIG);
    (VOID)unlink(TC13_NEWF);
    (VOID)rmdir(TC13_DIR);
    return LOS_OK;
}

VOID ItLosShell013(VOID)
{
    TEST_ADD_CASE("ItLosShell013", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_FS_LITTLEFS */
