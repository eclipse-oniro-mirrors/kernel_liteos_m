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
#include "shell_pri.h"
#include <fcntl.h>
#include <unistd.h>

#ifdef LOSCFG_FS_LITTLEFS

#define SHELL043_DIR "/littlefs"
#define SHELL043_FILE_PREFIX "tc_tab043_"
#define SHELL043_FILE_SHORT SHELL043_FILE_PREFIX "s"
#define SHELL043_FILE_LONG SHELL043_FILE_PREFIX "longer"
#define SHELL043_FILE_UNIQUE "uv_target"
#define SHELL043_FILE_CNT 3
#define SHELL043_ARG_LEN 21
#define SHELL043_ARG_CNT 12

static INT32 TestShell043MakeFile(const CHAR *name)
{
    CHAR path[CMD_MAX_PATH] = {0};
    INT32 fd;

    (VOID)snprintf_s(path, sizeof(path), sizeof(path) - 1, "%s/%s", SHELL043_DIR, name);
    fd = open(path, O_CREAT | O_RDWR, 0666); /* 0666:file permission */
    if (fd < 0) {
        return -1;
    }
    (VOID)close(fd);
    return 0;
}

static UINT32 TestShell043BuildLongLine(CHAR *buf, UINT32 size)
{
    UINT32 loop;
    CHAR arg[SHELL043_ARG_LEN + 1] = {0};

    (VOID)memset_s(arg, sizeof(arg), 'a', SHELL043_ARG_LEN);
    (VOID)strcpy_s(buf, size, "cp ");
    for (loop = 0; loop < SHELL043_ARG_CNT; loop++) {
        (VOID)strcat_s(buf, size, arg);
        (VOID)strcat_s(buf, size, " ");
    }
    (VOID)strcat_s(buf, size, "uv");
    return (UINT32)strlen(buf);
}

/* Summary: OsShellInit/OsGetShellCb/OsShellCmdCd; expects OK/1, shellCB!=NULL=1. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    INT32 tabRet;
    INT32 makeRet;
    UINT32 len;
    UINT32 loop;
    CHAR cmdBuf[SHOW_MAX_LEN + 8] = {0};
    CHAR savedDir[PATH_MAX] = {0};
    ShellCB *shellCB = NULL;
    const CHAR *files[SHELL043_FILE_CNT] = {SHELL043_FILE_UNIQUE, SHELL043_FILE_SHORT, SHELL043_FILE_LONG};
    const CHAR *argvCd[1] = {SHELL043_DIR};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    shellCB = OsGetShellCb();
    ICUNIT_ASSERT_EQUAL(shellCB != NULL, 1, 0);
    (VOID)strcpy_s(savedDir, PATH_MAX, shellCB->shellWorkingDirectory);

    for (loop = 0; loop < SHELL043_FILE_CNT; loop++) {
        (VOID)unlink(files[loop]);
    }
    ret = (UINT32)OsShellCmdCd(1, argvCd); /* 1:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    for (loop = 0; loop < SHELL043_FILE_CNT; loop++) {
        makeRet = TestShell043MakeFile(files[loop]);
        ICUNIT_GOTO_EQUAL(makeRet, 0, makeRet, EXIT);
    }

    (VOID)strcpy_s(cmdBuf, sizeof(cmdBuf), "cat ");
    len = (UINT32)strlen(cmdBuf);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet >= (INT32)SHELL043_FILE_CNT, 1, tabRet, EXIT);

    (VOID)memset_s(cmdBuf, sizeof(cmdBuf), 0, sizeof(cmdBuf));
    (VOID)strcpy_s(cmdBuf, sizeof(cmdBuf), "cat " SHELL043_FILE_PREFIX);
    len = (UINT32)strlen(cmdBuf);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet, 2, tabRet, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(cmdBuf, "cat " SHELL043_FILE_PREFIX, 0, EXIT);

    (VOID)memset_s(cmdBuf, sizeof(cmdBuf), 0, sizeof(cmdBuf));
    len = TestShell043BuildLongLine(cmdBuf, sizeof(cmdBuf));
    ICUNIT_GOTO_EQUAL(len, SHOW_MAX_LEN - 3, len, EXIT);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet, 1, tabRet, EXIT);
    ICUNIT_GOTO_EQUAL(len, SHOW_MAX_LEN - 1, len, EXIT);
    ICUNIT_GOTO_EQUAL((UINT32)strlen(cmdBuf), SHOW_MAX_LEN - 1, (UINT32)strlen(cmdBuf), EXIT);

EXIT:
    for (loop = 0; loop < SHELL043_FILE_CNT; loop++) {
        (VOID)unlink(files[loop]);
    }
    (VOID)strcpy_s(shellCB->shellWorkingDirectory, PATH_MAX, savedDir);

    return LOS_OK;
}

VOID ItLosShell043(VOID)
{
    TEST_ADD_CASE("ItLosShell043", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_FS_LITTLEFS */
