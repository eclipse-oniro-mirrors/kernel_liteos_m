/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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

/* 前置条件: 套件入口在 LOSCFG_FS_LITTLEFS 下挂载 RAM littlefs 到 /littlefs, 本用例在其下创建补全用的文件 */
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

/* 对 line 做 Tab 补全, 校验返回的匹配数、补全后的整行与偏移 */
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

    /* 前置: 清掉上次运行的残留, 切到 /littlefs 并创建补全用的文件与目录 */
    (VOID)unlink(SHELL036_DIR "/" SHELL036_FILE_A);
    (VOID)unlink(SHELL036_DIR "/" SHELL036_FILE_B);
    (VOID)rmdir(SHELL036_DIR "/" SHELL036_SUBDIR);
    (VOID)OsShellCmdCd(1, argvCd); /* 1:count of parameters; 返回值恒为 0, 结果由下一行的工作目录断言确认 */
    ICUNIT_GOTO_STRING_EQUAL(OsShellGetWorkingDirtectory(), SHELL036_DIR, 0, EXIT);
    ret = (UINT32)TestShell036MakeFile(SHELL036_DIR "/" SHELL036_FILE_A);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = (UINT32)TestShell036MakeFile(SHELL036_DIR "/" SHELL036_FILE_B);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = (UINT32)mkdir(SHELL036_DIR "/" SHELL036_SUBDIR, 0777); /* 0777:dir permission */
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* F-Pos: 唯一前缀匹配 -> 补全为完整文件名, 返回 1 */
    cmpRet = TestShell036Complete(cmdBuf, "cat tc_tab036_al", 1, "cat " SHELL036_FILE_A);
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    /* F-Pos: 多个匹配 -> 不补全(仅列出候选), 返回 2 */
    cmpRet = TestShell036Complete(cmdBuf, "cat tc_tab036_", 2, "cat tc_tab036_");
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    /* F-Neg: 无匹配 -> 不改动, 返回 0 */
    cmpRet = TestShell036Complete(cmdBuf, "cat tc_tab036_zz", 0, "cat tc_tab036_zz");
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    /* F-Pos: 目录名同样可补全 */
    cmpRet = TestShell036Complete(cmdBuf, "cd tc_dir03", 1, "cd " SHELL036_SUBDIR);
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    /* F-Pos: 首个 token(无命令名前缀)无命令匹配时走同一套文件补全 */
    cmpRet = TestShell036Complete(cmdBuf, "tc_tab036_be", 1, SHELL036_FILE_B);
    ICUNIT_GOTO_EQUAL(cmpRet, 0, cmpRet, EXIT);

    /* F-Pos: 经行编辑路径按 Tab 同样补全 */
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

    /* F-Pos: date -r 读取文件修改时间, 返回 0 */
    ret = (UINT32)OsShellCmdDate(3, argvR); /* 3:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* F-Neg: date -r 指向不存在的文件, 返回 DATE_ERR */
    ret = (UINT32)OsShellCmdDate(3, argvRMiss); /* 3:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, (UINT32)SHELL036_DATE_ERR, ret, EXIT);

EXIT:
    /* 清理: 恢复工作目录(qemu 上根目录无法打开, cd / 不生效, 直接写回保存值), 删除临时文件与目录;
     * 无论断言是否失败都执行, 失败提前跳转时也不把临时文件和工作目录留给后续用例 */
    (VOID)strcpy_s(shellCB->shellWorkingDirectory, PATH_MAX, savedDir);
    (VOID)unlink(SHELL036_DIR "/" SHELL036_FILE_A);
    (VOID)unlink(SHELL036_DIR "/" SHELL036_FILE_B);
    (VOID)rmdir(SHELL036_DIR "/" SHELL036_SUBDIR);

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell036
 * @tc.desc     验证 Tab 文件名补全(OsTabCompletion 的文件分支): 唯一前缀匹配补全为完整文件名(返回 1);
 *              多个匹配不补全仅列出(返回 2); 无匹配不改动(返回 0); 目录名可补全;
 *              首个 token 无命令匹配时走文件补全; 经行编辑路径按 Tab 同样补全;
 *              date -r 读取文件修改时间返回 0, 文件不存在返回 DATE_ERR
 */
VOID ItLosShell036(VOID)
{
    TEST_ADD_CASE("ItLosShell036", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_USE_SHELL == 1 && LOSCFG_FS_VFS == 1 && LOSCFG_FS_LITTLEFS */
