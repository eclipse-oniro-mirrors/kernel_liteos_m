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
#include <errno.h>

#ifdef LOSCFG_FS_LITTLEFS

#define SHELL047_DIR "/littlefs/"
#define SHELL047_LONG_NAME_LEN 600
#define SHELL047_WC_SRC "tc_cp047_a"
#define SHELL047_WC_SRC2 "tc_cp047_b"
#define SHELL047_WC_DST "tc_cp047_dst"
#define SHELL047_WC_PATTERN SHELL047_DIR "tc_cp047_*"
#define SHELL047_FILE_CNT 3
#define SHELL047_PATH_BUF_LEN (SHELL047_LONG_NAME_LEN + 32)

static INT32 TestShell047MakeFile(const CHAR *path)
{
    INT32 fd = open(path, O_CREAT | O_RDWR, 0666); /* 0666:file permission */

    if (fd < 0) {
        return -1;
    }
    (VOID)close(fd);
    return 0;
}

/* Summary: OsShellInit/OsShellCmdDate/OsShellCmdCp; expects OK, makeRet=0. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;
    INT32 normRet;
    INT32 dateRet;
    INT32 makeRet;
    INT32 cpRet = 0;
    CHAR *fullpath = NULL;
    CHAR longPath[SHELL047_PATH_BUF_LEN] = {0};
    const CHAR *argvDateR[3] = {"date", "-r", longPath};
    const CHAR *argvWc[2] = {SHELL047_WC_PATTERN, SHELL047_DIR SHELL047_WC_DST};
    const CHAR *files[SHELL047_FILE_CNT] = {SHELL047_DIR SHELL047_WC_SRC,
                                            SHELL047_DIR SHELL047_WC_SRC2,
                                            SHELL047_DIR SHELL047_WC_DST};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    for (loop = 0; loop < SHELL047_FILE_CNT; loop++) {
        (VOID)unlink(files[loop]);
    }

    (VOID)strcpy_s(longPath, sizeof(longPath), SHELL047_DIR);
    (VOID)memset_s(longPath + strlen(SHELL047_DIR), SHELL047_LONG_NAME_LEN, 'a', SHELL047_LONG_NAME_LEN);
    normRet = VfsNormalizePath("/", longPath, &fullpath);

    dateRet = OsShellCmdDate(3, argvDateR); /* 3:count of parameters */

    for (loop = 0; loop < SHELL047_FILE_CNT; loop++) {
        makeRet = TestShell047MakeFile(files[loop]);
        ICUNIT_GOTO_EQUAL(makeRet, 0, makeRet, EXIT);
    }
    cpRet = OsShellCmdCp(2, argvWc); /* 2:count of parameters */

EXIT:
    for (loop = 0; loop < SHELL047_FILE_CNT; loop++) {
        (VOID)unlink(files[loop]);
    }

    ICUNIT_ASSERT_EQUAL(normRet, -ENAMETOOLONG, normRet);
    ICUNIT_ASSERT_EQUAL(fullpath == NULL, 1, 0);
    ICUNIT_ASSERT_EQUAL(dateRet, -1, dateRet);
    ICUNIT_ASSERT_EQUAL(cpRet, -1, cpRet);

    return LOS_OK;
}

VOID ItLosShell047(VOID)
{
    TEST_ADD_CASE("ItLosShell047", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_FS_LITTLEFS */
