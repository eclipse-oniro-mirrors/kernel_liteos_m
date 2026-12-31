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
#include "shmsg.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#if (LOSCFG_USE_SHELL == 1) && (LOSCFG_FS_VFS == 1) && defined(LOSCFG_FS_LITTLEFS)

#define SHELL036_DIR "/littlefs"
#define SHELL036_FILE_A "tc_tab036_alpha"
#define SHELL036_FILE_B "tc_tab036_beta"
#define SHELL036_SUBDIR "tc_dir036"
#define SHELL036_DATE_ERR (-1)

static VOID TestShell036Sink(const CHAR *fmt, ...)
{
    (VOID)fmt;
}

static INT32 TestShell036MakeFile(const CHAR *path)
{
    INT32 fd = open(path, O_CREAT | O_RDWR, 0666); /* 0666:file permission */
    if (fd < 0) {
        return -1;
    }
    (VOID)close(fd);
    return 0;
}

static INT32 TestShell036Complete(CHAR *buf, const CHAR *line, INT32 expectCount, const CHAR *expectLine)
{
    INT32 ret;
    UINT32 len;

    (VOID)memset_s(buf, SHOW_MAX_LEN, 0, SHOW_MAX_LEN);
    (VOID)strcpy_s(buf, SHOW_MAX_LEN, line);
    len = (UINT32)strlen(buf);
    ret = OsTabCompletion(buf, &len);
    if (ret != expectCount) {
        return -1;
    }
    if (strcmp(buf, expectLine) != 0) {
        return -2;
    }
    if (len != (UINT32)strlen(expectLine)) {
        return -3;
    }
    return 0;
}

/* Summary: LOS_OsShellInit/OsGetShellCb; expects OK/SHELL036_DIR/(UINT32)SHELL036_DATE_ERR, shellCB!=NULL=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    INT32 cmpRet;
    CHAR cmdBuf[SHOW_MAX_LEN] = {0};
    CHAR savedDir[PATH_MAX] = {0};
    const CHAR *tabLine = "cat tc_tab036_al";
    const CHAR *argvCd[1] = {SHELL036_DIR};
    const CHAR *argvR[3] = {"date", "-r", SHELL036_DIR "/" SHELL036_FILE_A};
    const CHAR *argvRMiss[3] = {"date", "-r", SHELL036_DIR "/tc_tab036_nosuch"};
    ShellCB *shellCB = NULL;

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    shellCB = OsGetShellCb();
    ICUNIT_ASSERT_EQUAL(shellCB != NULL, 1, 0);
    (VOID)strcpy_s(savedDir, PATH_MAX, shellCB->shellWorkingDirectory);

    (VOID)unlink(SHELL036_DIR "/" SHELL036_FILE_A);
    (VOID)unlink(SHELL036_DIR "/" SHELL036_FILE_B);
    (VOID)rmdir(SHELL036_DIR "/" SHELL036_SUBDIR);
    (VOID)OsShellCmdCd(1, argvCd);
    ICUNIT_GOTO_STRING_EQUAL(OsShellGetWorkingDirectory(), SHELL036_DIR, 0, EXIT);
    ret = (UINT32)TestShell036MakeFile(SHELL036_DIR "/" SHELL036_FILE_A);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = (UINT32)TestShell036MakeFile(SHELL036_DIR "/" SHELL036_FILE_B);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = (UINT32)mkdir(SHELL036_DIR "/" SHELL036_SUBDIR, 0777); /* 0777:dir permission */
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    cmpRet = TestShell036Complete(cmdBuf, "cat tc_tab036_al", 1, "cat " SHELL036_FILE_A);
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    cmpRet = TestShell036Complete(cmdBuf, "cat tc_tab036_", 2, "cat tc_tab036_");
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    cmpRet = TestShell036Complete(cmdBuf, "cat tc_tab036_zz", 0, "cat tc_tab036_zz");
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    cmpRet = TestShell036Complete(cmdBuf, "cd tc_dir03", 1, "cd " SHELL036_SUBDIR);
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    cmpRet = TestShell036Complete(cmdBuf, "tc_tab036_be", 1, SHELL036_FILE_B);
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    shellCB->shellBufOffset = 0;
    (VOID)memset_s(shellCB->shellBuf, SHOW_MAX_LEN, 0, SHOW_MAX_LEN);
    for (i = 0; tabLine[i] != '\0'; i++) {
        ShellCmdLineParse(tabLine[i], TestShell036Sink, shellCB);
    }
    ShellCmdLineParse('\t', TestShell036Sink, shellCB);
    ICUNIT_GOTO_STRING_EQUAL(shellCB->shellBuf, "cat " SHELL036_FILE_A, 0, EXIT);
    ICUNIT_GOTO_EQUAL(shellCB->shellBufOffset, (UINT32)strlen("cat " SHELL036_FILE_A), shellCB->shellBufOffset, EXIT);
    shellCB->shellBufOffset = 0;
    (VOID)memset_s(shellCB->shellBuf, SHOW_MAX_LEN, 0, SHOW_MAX_LEN);

    ret = (UINT32)OsShellCmdDate(3, argvR); /* 3:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = (UINT32)OsShellCmdDate(3, argvRMiss); /* 3:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)SHELL036_DATE_ERR, ret, EXIT);

EXIT:
    (VOID)strcpy_s(shellCB->shellWorkingDirectory, PATH_MAX, savedDir);
    (VOID)unlink(SHELL036_DIR "/" SHELL036_FILE_A);
    (VOID)unlink(SHELL036_DIR "/" SHELL036_FILE_B);
    (VOID)rmdir(SHELL036_DIR "/" SHELL036_SUBDIR);

    return LOS_OK;
}

VOID ItLosShell036(VOID)
{
    TEST_ADD_CASE("ItLosShell036", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_USE_SHELL == 1 && LOSCFG_FS_VFS == 1 && LOSCFG_FS_LITTLEFS */
