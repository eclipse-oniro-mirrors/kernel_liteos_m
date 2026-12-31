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

#define TC14_DIR     "/littlefs/tc14"
#define TC14_A       "/littlefs/tc14/a.txt"
#define TC14_B       "/littlefs/tc14/b.txt"
#define TC14_C       "/littlefs/tc14/c.txt"
#define TC14_W       "/littlefs/tc14/w"
#define TC14_W1      "/littlefs/tc14/w/w1.txt"
#define TC14_N1      "/littlefs/tc14/n1/f.txt"
#define TC14_N2      "/littlefs/tc14/n2/f.txt"
#define TC14_DD      "/littlefs/tc14/dd"
#define SRC14        "/littlefs/src14.txt"
#define CP_FD_MAX    280

static CHAR g_deepDir[150];
static CHAR g_deepSrc[150];
static int g_fds[CP_FD_MAX];

static UINT32 CheckFileContent(const CHAR *path, const CHAR *expect, INT32 len)
{
    INT32 fd;
    CHAR buf[16];
    INT32 rd;

    fd = open(path, O_RDONLY);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (VOID)memset_s(buf, sizeof(buf), 0, sizeof(buf));
    rd = read(fd, buf, sizeof(buf) - 1);
    (VOID)close(fd);
    ICUNIT_ASSERT_EQUAL(rd, len, rd);
    ICUNIT_ASSERT_EQUAL(memcmp(buf, expect, len), 0, rd);
    return LOS_OK;
}

/* Summary: OsShellCmdCp(2); expects OK/4/3/..., fd!=-1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    INT32 opened = 0;
    INT32 i;
    struct stat st = {0};
    const CHAR *argvBasic[2] = {TC14_A, TC14_C};
    const CHAR *argvSame[2] = {TC14_A, TC14_A};
    const CHAR *argvSrcDir[2] = {TC14_DIR, "/littlefs/tc14/x1"};
    const CHAR *argvSrcMiss[2] = {"/littlefs/noFile14", "/littlefs/tc14/x2"};
    const CHAR *argvDstNoDir[2] = {TC14_A, "/littlefs/tc14/nodir/out"};
    const CHAR *argvDstRegSlash[2] = {TC14_A, "/littlefs/tc14/a.txt/"};
    const CHAR *argvToDir[2] = {SRC14, TC14_DIR};
    const CHAR *argvWcMulti[2] = {"/littlefs/tc14/*.txt", "/littlefs/tc14/wcout"};
    const CHAR *argvWcSingle[2] = {"/littlefs/tc14/w/*.txt", "/littlefs/tc14/wout"};
    const CHAR *argvWcZero[2] = {"/littlefs/tc14/z*.txt", "/littlefs/tc14/zout"};
    const CHAR *argvWcToDir[2] = {"/littlefs/tc14/w/*.txt", TC14_DIR};
    const CHAR *argvWcNest[2] = {"/littlefs/tc14/n?/f.txt", "/littlefs/tc14/nout"};
    const CHAR *argvDeep[2] = {NULL, NULL};
    const CHAR *argvFd[2] = {TC14_A, "/littlefs/tc14/xfdst"};
    const CHAR *argvDstDir[2] = {TC14_A, TC14_DD};

    ret = mkdir(TC14_DIR, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open(TC14_A, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "AAAA", 4); /* 4, sizeof "AAAA" */
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    (VOID)close(fd);
    fd = -1;
    fd = open(TC14_B, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "BBBB", 4);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    (VOID)close(fd);
    fd = -1;
    fd = open(SRC14, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "SRC", 3); /* 3, sizeof "SRC" */
    ICUNIT_GOTO_EQUAL(ret, 3, ret, EXIT);
    (VOID)close(fd);
    fd = -1;
    ret = mkdir(TC14_W, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open(TC14_W1, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "WWWW", 4);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    (VOID)close(fd);
    fd = -1;
    ret = mkdir("/littlefs/tc14/n1", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir("/littlefs/tc14/n2", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open(TC14_N1, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (VOID)close(fd);
    fd = -1;
    fd = open(TC14_N2, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    (VOID)close(fd);
    fd = -1;
    ret = mkdir(TC14_DD, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir("/littlefs/tc14/dd/a.txt", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdCp(2, argvBasic);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckFileContent(TC14_C, "AAAA", 4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdCp(2, argvSame);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdCp(2, argvSrcDir);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdCp(2, argvSrcMiss);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdCp(2, argvDstNoDir);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdCp(2, argvDstRegSlash);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdCp(2, argvToDir);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckFileContent("/littlefs/tc14/src14.txt", "SRC", 3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdCp(2, argvWcMulti);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdCp(2, argvWcSingle);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckFileContent("/littlefs/tc14/wout", "WWWW", 4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdCp(2, argvWcZero);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ret = stat("/littlefs/tc14/zout", &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = OsShellCmdCp(2, argvWcToDir);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckFileContent("/littlefs/tc14/w1.txt", "WWWW", 4);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdCp(2, argvWcNest);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = mkdir("/littlefs/tc14/solo", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open("/littlefs/tc14/solo/a.txt", O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "NEST", 4); /* 4, sizeof "NEST" */
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    (VOID)close(fd);
    fd = -1;
    {
        const CHAR *argvWcNest1[2] = {"/littlefs/tc14/sol?/a.txt", "/littlefs/tc14/soloout"};
        ret = OsShellCmdCp(2, argvWcNest1);
        ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
        ret = CheckFileContent("/littlefs/tc14/soloout", "NEST", 4);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    }

    {
        const CHAR *argvDstMissSlash[2] = {TC14_A, "/littlefs/tc14/nodir2/"};
        ret = OsShellCmdCp(2, argvDstMissSlash);
        ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    }

    (VOID)memset_s(g_deepDir, sizeof(g_deepDir), 'D', sizeof(g_deepDir) - 1);
    (VOID)memcpy_s(g_deepDir, sizeof(g_deepDir), "/littlefs/", 10); /* 10, sizeof "/littlefs/" */
    g_deepDir[sizeof(g_deepDir) - 1] = '\0';
    (VOID)memset_s(g_deepSrc, sizeof(g_deepSrc), 'F', sizeof(g_deepSrc) - 1);
    (VOID)memcpy_s(g_deepSrc, sizeof(g_deepSrc), "/littlefs/", 10);
    g_deepSrc[sizeof(g_deepSrc) - 1] = '\0';
    ret = mkdir(g_deepDir, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = open(g_deepSrc, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = write(fd, "DEEP", 4);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);
    (VOID)close(fd);
    fd = -1;
    argvDeep[0] = g_deepSrc;
    argvDeep[1] = g_deepDir;
    ret = OsShellCmdCp(2, argvDeep);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    for (i = 0; i < CP_FD_MAX; i++) {
        fd = open(TC14_A, O_RDONLY);
        if (fd == -1) {
            break;
        }
        g_fds[opened++] = fd;
    }
    fd = -1;
    ICUNIT_GOTO_NOT_EQUAL(opened, 0, opened, EXIT_FD);
    ret = OsShellCmdCp(2, argvFd);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT_FD);
    ret = stat("/littlefs/tc14/xfdst", &st);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT_FD);

EXIT_FD:
    for (i = 0; i < opened; i++) {
        (VOID)close(g_fds[i]);
    }
    opened = 0;

    ret = OsShellCmdCp(2, argvDstDir);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

EXIT:
    for (i = 0; i < opened; i++) {
        (VOID)close(g_fds[i]);
    }
    if (fd >= 0) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC14_A);
    (VOID)unlink(TC14_B);
    (VOID)unlink(TC14_C);
    (VOID)unlink("/littlefs/tc14/src14.txt");
    (VOID)unlink(TC14_W1);
    (VOID)unlink("/littlefs/tc14/wout");
    (VOID)unlink("/littlefs/tc14/w1.txt");
    (VOID)unlink(TC14_N1);
    (VOID)unlink(TC14_N2);
    (VOID)unlink("/littlefs/tc14/solo/a.txt");
    (VOID)unlink("/littlefs/tc14/soloout");
    (VOID)rmdir("/littlefs/tc14/solo");
    (VOID)rmdir("/littlefs/tc14/dd/a.txt");
    (VOID)rmdir(TC14_DD);
    (VOID)rmdir("/littlefs/tc14/n1");
    (VOID)rmdir("/littlefs/tc14/n2");
    (VOID)rmdir(TC14_W);
    (VOID)rmdir(TC14_DIR);
    (VOID)unlink(g_deepSrc);
    (VOID)rmdir(g_deepDir);
    (VOID)unlink(SRC14);
    return LOS_OK;
}

VOID ItLosShell014(VOID)
{
    TEST_ADD_CASE("ItLosShell014", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_FS_LITTLEFS */
