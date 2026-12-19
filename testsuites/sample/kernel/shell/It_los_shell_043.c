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
#include "shell_pri.h"
#include <fcntl.h>
#include <unistd.h>

#ifdef LOSCFG_FS_LITTLEFS

#define SHELL043_DIR "/littlefs"
#define SHELL043_FILE_PREFIX "tc_tab043_" /* 临时文件名的前缀, 与其他用例的临时文件名互不包含 */
#define SHELL043_FILE_SHORT SHELL043_FILE_PREFIX "s"     /* 先创建的短文件名 */
#define SHELL043_FILE_LONG SHELL043_FILE_PREFIX "longer" /* 后创建的长文件名, 与短文件名共用前缀 */
#define SHELL043_FILE_UNIQUE "uv_target"      /* 前缀唯一的文件名 */
#define SHELL043_FILE_CNT 3
#define SHELL043_ARG_LEN 21           /* 构造长命令行时每个参数的长度 */
#define SHELL043_ARG_CNT 12           /* 参数个数, 使命令行长度距缓冲上限差 3 */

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

/* 构造 "cp " + 若干长参数 + 前缀, 使当前行长度距缓冲上限差 3 */
static UINT32 TestShell043BuildLongLine(CHAR *buf, UINT32 size)
{
    UINT32 loop;
    CHAR arg[SHELL043_ARG_LEN + 1] = {0}; /* 末尾的 '\0' 由初始化置上, memset_s 只填充参数字符 */

    (VOID)memset_s(arg, sizeof(arg), 'a', SHELL043_ARG_LEN);
    (VOID)strcpy_s(buf, size, "cp ");
    for (loop = 0; loop < SHELL043_ARG_CNT; loop++) {
        (VOID)strcat_s(buf, size, arg);
        (VOID)strcat_s(buf, size, " ");
    }
    (VOID)strcat_s(buf, size, "uv");
    return (UINT32)strlen(buf);
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    INT32 tabRet;
    INT32 makeRet;
    UINT32 len;
    UINT32 loop;
    CHAR cmdBuf[SHOW_MAX_LEN + 8] = {0}; /* 补全在缓冲末尾写结尾符, 需比 SHOW_MAX_LEN 多出余量 */
    CHAR savedDir[PATH_MAX] = {0};
    ShellCB *shellCB = NULL;
    const CHAR *files[SHELL043_FILE_CNT] = {SHELL043_FILE_UNIQUE, SHELL043_FILE_SHORT, SHELL043_FILE_LONG};
    const CHAR *argvCd[1] = {SHELL043_DIR};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    shellCB = OsGetShellCb();
    ICUNIT_ASSERT_EQUAL(shellCB != NULL, 1, 0);
    (VOID)strcpy_s(savedDir, PATH_MAX, shellCB->shellWorkingDirectory);

    /* 前置: 清掉上次运行的残留, 切到 /littlefs 并创建补全用的文件 */
    for (loop = 0; loop < SHELL043_FILE_CNT; loop++) {
        (VOID)unlink(files[loop]);
    }
    ret = (UINT32)OsShellCmdCd(1, argvCd); /* 1:count of parameters */
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    for (loop = 0; loop < SHELL043_FILE_CNT; loop++) {
        makeRet = TestShell043MakeFile(files[loop]);
        ICUNIT_GOTO_EQUAL(makeRet, 0, makeRet, EXIT);
    }

    /* F-Pos: 输入以空格结尾时文件名补全匹配当前目录下的全部条目 */
    (VOID)strcpy_s(cmdBuf, sizeof(cmdBuf), "cat ");
    len = (UINT32)strlen(cmdBuf);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet >= (INT32)SHELL043_FILE_CNT, 1, tabRet, EXIT);

    /* F-Pos: 前缀对应多个文件时不补全, 返回候选个数 */
    (VOID)memset_s(cmdBuf, sizeof(cmdBuf), 0, sizeof(cmdBuf));
    (VOID)strcpy_s(cmdBuf, sizeof(cmdBuf), "cat " SHELL043_FILE_PREFIX);
    len = (UINT32)strlen(cmdBuf);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet, 2, tabRet, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(cmdBuf, "cat " SHELL043_FILE_PREFIX, 0, EXIT);

    /* F-Pos: 当前行长度为上限减 3 时补全, 写入 2 个字符后到达上限并停止 */
    (VOID)memset_s(cmdBuf, sizeof(cmdBuf), 0, sizeof(cmdBuf));
    len = TestShell043BuildLongLine(cmdBuf, sizeof(cmdBuf));
    ICUNIT_GOTO_EQUAL(len, SHOW_MAX_LEN - 3, len, EXIT);
    tabRet = OsTabCompletion(cmdBuf, &len);
    ICUNIT_GOTO_EQUAL(tabRet, 1, tabRet, EXIT);
    ICUNIT_GOTO_EQUAL(len, SHOW_MAX_LEN - 1, len, EXIT);
    ICUNIT_GOTO_EQUAL((UINT32)strlen(cmdBuf), SHOW_MAX_LEN - 1, (UINT32)strlen(cmdBuf), EXIT);

EXIT:
    /* 清理: 删除临时文件, 工作目录写回为进入用例时的值(qemu 上 cd / 不生效)。
     * 无论断言是否失败都执行, 失败提前跳转时也不把临时文件和工作目录留给后续用例 */
    for (loop = 0; loop < SHELL043_FILE_CNT; loop++) {
        (VOID)unlink(files[loop]);
    }
    (VOID)strcpy_s(shellCB->shellWorkingDirectory, PATH_MAX, savedDir);

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell043
 * @tc.desc     验证 Tab 补全的文件名边界: 输入以空格结尾时匹配当前目录全部条目;
 *              前缀对应多个文件时不补全并返回候选个数;
 *              当前行距缓冲上限差 3 时补全, 写入 2 个字符后到达上限并停止
 */
VOID ItLosShell043(VOID)
{
    TEST_ADD_CASE("ItLosShell043", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_FS_LITTLEFS */
