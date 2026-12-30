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

#if defined(LOSCFG_SHELL)

/* Summary: Shell; expects OK/-EINVAL/-ENAMETOOLONG, out="/work/file". */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    CHAR *out = NULL;
    static CHAR bigDir[601];
    static CHAR bigName[251];
    static CHAR pathName[300];

    ret = VfsNormalizePath("/dir", "file", NULL);
    ICUNIT_GOTO_EQUAL(ret, -EINVAL, ret, EXIT);

    ret = VfsNormalizePath("/dir", NULL, &out);
    ICUNIT_GOTO_EQUAL(ret, -EINVAL, ret, EXIT);

    ret = VfsNormalizePath("/dir", "", &out);
    ICUNIT_GOTO_EQUAL(ret, -EINVAL, ret, EXIT);

    (VOID)memset_s(pathName, sizeof(pathName), 'a', sizeof(pathName) - 1);
    pathName[sizeof(pathName) - 1] = '\0';
    ret = VfsNormalizePath("/dir", pathName, &out);
    ICUNIT_GOTO_EQUAL(ret, -ENAMETOOLONG, ret, EXIT);

    ret = VfsNormalizePath(NULL, "file", &out);
    ICUNIT_GOTO_EQUAL(ret, -EINVAL, ret, EXIT);

    (VOID)memset_s(bigDir, sizeof(bigDir), 'd', sizeof(bigDir) - 1);
    bigDir[sizeof(bigDir) - 1] = '\0';
    ret = VfsNormalizePath(bigDir, "f", &out);
    ICUNIT_GOTO_EQUAL(ret, -ENAMETOOLONG, ret, EXIT);

    ret = VfsNormalizePath(NULL, "//x", &out);
    ICUNIT_GOTO_EQUAL(ret, -EINVAL, ret, EXIT);

    (VOID)memset_s(bigName, sizeof(bigName), 'n', sizeof(bigName) - 1);
    bigName[sizeof(bigName) - 1] = '\0';
    ret = VfsNormalizePath(bigName, bigName, &out);
    ICUNIT_GOTO_EQUAL(ret, -ENAMETOOLONG, ret, EXIT);

    ret = VfsNormalizePath("/work", "file", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/work/file", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath("/work", "./file", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/work/file", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/a//b///c", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/a/b/c", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/a/./b", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/a/b", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/a/b/../c", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/a/c", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/a/../..", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/..", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/a/..", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/.", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/a/.", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/a", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/a/b/", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/a/b", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath("/work", "a/../b", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/work/b", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath("/work", "..lit", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/work/..lit", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath("/work", ".hid", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/work/.hid", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath(NULL, "/", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/", 0, EXIT);
    free(out);
    out = NULL;

    ret = VfsNormalizePath("/work", "/abc/def", &out);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(out, "/abc/def", 0, EXIT);
    free(out);
    out = NULL;

EXIT:
    if (out != NULL) {
        free(out);
    }
    return LOS_OK;
}

VOID ItLosShell010(VOID)
{
    TEST_ADD_CASE("ItLosShell010", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
