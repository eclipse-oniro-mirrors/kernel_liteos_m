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

#ifdef LOSCFG_SHELL_LK

/* shell_lk.c 中日志级别的默认值: 输出级别为 2, 模块级别为 0 */
#define SHELL045_TRACE_LEVEL_DEFAULT "2"
#define SHELL045_MODULE_LEVEL_DEFAULT "0"
#define SHELL045_TRACE_LEVEL_SET "4"
#define SHELL045_TRACE_LEVEL_NAME "INFO" /* 输出级别 4 的名称, 级别编号见 shell_lk.h */
#define SHELL045_MODULE_LEVEL_SET "2"

/* 内核没有在头文件中导出读取当前输出级别的接口, 这里按 shell_lk.c 中的实现原型声明, 用于回读设置结果 */
extern const CHAR *OsLkCurLogLvGet(VOID);

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    INT32 levelRet;
    INT32 moduleRet;
    INT32 restoreLevelRet;
    INT32 restoreModuleRet;
    const CHAR *levelBefore = NULL;
    const CHAR *levelAfterSet = NULL;
    const CHAR *levelAfterRestore = NULL;
    const CHAR *argvLevel[2] = {"level", SHELL045_TRACE_LEVEL_SET};
    const CHAR *argvModule[2] = {"module", SHELL045_MODULE_LEVEL_SET};
    const CHAR *argvRestoreLevel[2] = {"level", SHELL045_TRACE_LEVEL_DEFAULT};
    const CHAR *argvRestoreModule[2] = {"module", SHELL045_MODULE_LEVEL_DEFAULT};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    levelBefore = OsLkCurLogLvGet();

    /* F-Pos: log level 设置输出级别, 回读到的当前级别随之变化 */
    levelRet = CmdLog(2, argvLevel); /* 2:count of parameters */
    levelAfterSet = OsLkCurLogLvGet();

    /* F-Pos: log module 设置模块级别(内核没有读取模块级别的接口, 只能验证返回值) */
    moduleRet = CmdLog(2, argvModule); /* 2:count of parameters */

    /* 清理: 两个级别都恢复为默认值, 否则会影响后续用例的日志输出 */
    restoreLevelRet = CmdLog(2, argvRestoreLevel); /* 2:count of parameters */
    levelAfterRestore = OsLkCurLogLvGet();
    restoreModuleRet = CmdLog(2, argvRestoreModule); /* 2:count of parameters */

    ICUNIT_ASSERT_EQUAL(levelRet, 0, levelRet);
    ICUNIT_ASSERT_STRING_EQUAL(levelAfterSet, SHELL045_TRACE_LEVEL_NAME, 0);
    ICUNIT_ASSERT_EQUAL(moduleRet, 0, moduleRet);
    ICUNIT_ASSERT_EQUAL(restoreLevelRet, 0, restoreLevelRet);
    ICUNIT_ASSERT_STRING_EQUAL(levelAfterRestore, levelBefore, 0);
    ICUNIT_ASSERT_EQUAL(restoreModuleRet, 0, restoreModuleRet);

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell045
 * @tc.desc     验证 log 命令设置日志级别: log level 设置输出级别, 返回 0 且回读到的当前级别随之变化;
 *              log module 设置模块级别并返回 0(内核没有读取模块级别的接口, 不验证设置结果);
 *              用例结束前两个级别均恢复为默认值
 */
VOID ItLosShell045(VOID)
{
    TEST_ADD_CASE("ItLosShell045", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL_LK */
