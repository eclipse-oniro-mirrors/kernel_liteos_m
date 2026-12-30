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
#include <dirent.h>

#if defined(LOSCFG_SHELL) && defined(LOSCFG_FS_LITTLEFS)

#define TC15_BASE  "/littlefs/tc15"
#define TC15_F1    "/littlefs/tc15/f1"
#define TC15_D1    "/littlefs/tc15/d1"
#define TC15_QDIR  "/littlefs/tc15/qdir"
#define DIR_HOLE_MAX 15

static CHAR g_deepA[211];
static CHAR g_deepC[256];
static CHAR g_deepA2[211];
static CHAR g_deepC2[255];

static UINT32 CheckPathExist(const CHAR *path, INT32 exist)
{
    struct stat st = {0};
    INT32 ret = stat(path, &st);
    if (exist == 1) {
        ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    } else {
        ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    }
    return LOS_OK;
}

static INT32 MakeFile(const CHAR *path)
{
    INT32 fd = open(path, O_CREAT | O_RDWR, 0666);
    if (fd == -1) {
        return -1;
    }
    (VOID)close(fd);
    return 0;
}

/* Summary: OsShellCmdRm/OsShellCmdRmdir(1); expects OK, opened!=DIR_HOLE_MAX. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    INT32 i;
    INT32 opened = 0;
    DIR *dirs[DIR_HOLE_MAX];
    const CHAR *argvF1[1] = {TC15_F1};
    const CHAR *argvD1[1] = {TC15_D1};
    const CHAR *argvRrR[2] = {"-r", TC15_BASE "/rr"};
    const CHAR *argvRrF1[2] = {"-r", TC15_F1};
    const CHAR *argvRrMiss[2] = {"-r", TC15_BASE "/no_such_015"};
    const CHAR *argvE[1] = {TC15_BASE "/e*"};
    const CHAR *argvG[1] = {TC15_BASE "/g*"};
    const CHAR *argvH[2] = {"-r", TC15_BASE "/h1*"};
    const CHAR *argvAbx[1] = {TC15_BASE "/m/ab?x"};
    const CHAR *argvAbStar[1] = {TC15_BASE "/m/ab*"};
    const CHAR *argvAq[1] = {TC15_BASE "/m/a?c"};
    const CHAR *argvAc[1] = {TC15_BASE "/m/a*c"};
    const CHAR *argvQqzz[1] = {TC15_BASE "/m/qq*zz"};
    const CHAR *argvStar[1] = {TC15_BASE "/m/*"};
    const CHAR *argvRoot[1] = {"/*zzq"};
    const CHAR *argvPdf[1] = {TC15_BASE "/p/d?/f"};
    const CHAR *argvRmQdir[2] = {"-r", TC15_QDIR};
    const CHAR *argvNe[1] = {TC15_BASE "/ne*"};
    const CHAR *argvRmdirE1[1] = {TC15_BASE "/e1"};

    ret = mkdir(TC15_BASE, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = MakeFile(TC15_F1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRm(1, argvF1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_F1, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = mkdir(TC15_D1, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRm(1, argvD1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_D1, 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)rmdir(TC15_D1);

    ret = MakeFile(TC15_F1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRm(2, argvRrF1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_F1, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = mkdir(TC15_BASE "/rr", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir(TC15_BASE "/rr/a", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir(TC15_BASE "/rr/a/b", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/rr/a/b/f");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRm(2, argvRrR);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/rr", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdRm(2, argvRrMiss);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = mkdir(TC15_BASE "/e1", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir(TC15_BASE "/e2", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRmdir(1, argvRmdirE1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/e1", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = mkdir(TC15_BASE "/ne1", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/ne1/x");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRmdir(1, argvNe);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/ne1", 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)unlink(TC15_BASE "/ne1/x");
    (VOID)rmdir(TC15_BASE "/ne1");

    ret = OsShellCmdRmdir(1, argvE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/e2", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = MakeFile(TC15_BASE "/g1.txt");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/g2.txt");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRm(1, argvG);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/g1.txt", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/g2.txt", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = mkdir(TC15_BASE "/h1", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/h1/in");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRm(2, argvH);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/h1", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = mkdir(TC15_BASE "/m", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/m/abc");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/m/acabc");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/m/ab");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/m/a1c");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/m/qqq");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRm(1, argvAbx);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/m/ab", 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsShellCmdRm(1, argvQqzz);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/m/qqq", 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdRm(1, argvAbStar);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/m/ab", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsShellCmdRm(1, argvAq);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/m/a1c", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsShellCmdRm(1, argvAc);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/m/abc", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/m/acabc", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdRm(1, argvStar);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/m/qqq", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = OsShellCmdRm(1, argvRoot);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist("/littlefs", 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)rmdir(TC15_BASE "/m");

    ret = mkdir(TC15_BASE "/p", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = mkdir(TC15_BASE "/p/d1", 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = MakeFile(TC15_BASE "/p/d1/f");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = OsShellCmdRm(1, argvPdf);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/p/d1/f", 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = CheckPathExist(TC15_BASE "/p/d1", 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)rmdir(TC15_BASE "/p/d1");
    (VOID)rmdir(TC15_BASE "/p");

    ret = mkdir(TC15_QDIR, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    for (i = 0; i < DIR_HOLE_MAX; i++) {
        dirs[i] = opendir(TC15_BASE);
        if (dirs[i] == NULL) {
            break;
        }
        opened++;
    }
    ICUNIT_GOTO_NOT_EQUAL(opened, DIR_HOLE_MAX, opened, EXIT);
    ret = OsShellCmdRm(2, argvRmQdir);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CheckPathExist(TC15_QDIR, 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    for (i = 0; i < opened; i++) {
        (VOID)closedir(dirs[i]);
    }
    opened = 0;
    (VOID)rmdir(TC15_QDIR);

    (VOID)memset_s(g_deepA, sizeof(g_deepA), 'A', sizeof(g_deepA) - 1);
    (VOID)memcpy_s(g_deepA, sizeof(g_deepA), "/littlefs/", 10); /* 10, sizeof "/littlefs/" */
    g_deepA[sizeof(g_deepA) - 1] = '\0';
    ret = mkdir(g_deepA, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (VOID)memcpy_s(g_deepC, sizeof(g_deepC), g_deepA, sizeof(g_deepA));
    g_deepC[sizeof(g_deepA) - 1] = '/';
    (VOID)memset_s(&g_deepC[sizeof(g_deepA)], sizeof(g_deepC) - sizeof(g_deepA), 'C',
                   sizeof(g_deepC) - sizeof(g_deepA) - 1);
    g_deepC[255] = '\0';
    ret = mkdir(g_deepC, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    {
        CHAR deepPattern[220];
        const CHAR *argvDeepRm[2] = {"-r", deepPattern};
        ret = snprintf_s(deepPattern, sizeof(deepPattern), sizeof(deepPattern) - 1, "%s/*/*", g_deepA);
        ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);
        ret = OsShellCmdRm(2, argvDeepRm);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }
    ret = CheckPathExist(g_deepC, 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = CheckPathExist(g_deepA, 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)rmdir(g_deepC);
    (VOID)rmdir(g_deepA);

    (VOID)memset_s(g_deepA2, sizeof(g_deepA2), 'B', sizeof(g_deepA2) - 1);
    (VOID)memcpy_s(g_deepA2, sizeof(g_deepA2), "/littlefs/", 10); /* 10, sizeof "/littlefs/" */
    g_deepA2[sizeof(g_deepA2) - 1] = '\0';
    ret = mkdir(g_deepA2, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (VOID)memcpy_s(g_deepC2, sizeof(g_deepC2), g_deepA2, sizeof(g_deepA2));
    g_deepC2[sizeof(g_deepA2) - 1] = '/';
    (VOID)memset_s(&g_deepC2[sizeof(g_deepA2)], sizeof(g_deepC2) - sizeof(g_deepA2), 'C',
                   sizeof(g_deepC2) - sizeof(g_deepA2) - 1);
    g_deepC2[254] = '\0';
    ret = mkdir(g_deepC2, 0777);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    {
        CHAR deepPattern2[220];
        const CHAR *argvDeepRm2[2] = {"-r", deepPattern2};
        ret = snprintf_s(deepPattern2, sizeof(deepPattern2), sizeof(deepPattern2) - 1, "%s/*/*", g_deepA2);
        ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);
        ret = OsShellCmdRm(2, argvDeepRm2);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }
    ret = CheckPathExist(g_deepC2, 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = CheckPathExist(g_deepA2, 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)rmdir(g_deepC2);
    (VOID)rmdir(g_deepA2);

EXIT:
    for (i = 0; i < opened; i++) {
        (VOID)closedir(dirs[i]);
    }
    if (fd >= 0) {
        (VOID)close(fd);
    }
    (VOID)unlink(TC15_BASE "/ne1/x");
    (VOID)rmdir(TC15_BASE "/ne1");
    (VOID)rmdir(TC15_QDIR);
    (VOID)rmdir(TC15_BASE "/p/d1");
    (VOID)rmdir(TC15_BASE "/p");
    (VOID)rmdir(TC15_BASE "/m");
    (VOID)rmdir(TC15_D1);
    (VOID)rmdir(g_deepC);
    (VOID)rmdir(g_deepA);
    (VOID)rmdir(g_deepC2);
    (VOID)rmdir(g_deepA2);
    (VOID)rmdir(TC15_BASE);

    return LOS_OK;
}

VOID ItLosShell015(VOID)
{
    TEST_ADD_CASE("ItLosShell015", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_FS_LITTLEFS */
