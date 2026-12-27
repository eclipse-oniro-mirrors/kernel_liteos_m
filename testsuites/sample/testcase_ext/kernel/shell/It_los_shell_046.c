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
#ifdef LOSCFG_BASE_IPC_SEM
#include "los_sem.h"
#endif

#ifdef LOSCFG_SHELL

#define SHELL046_MEM_WORDS 4      /* md/mw 操作的内存字数 */
#define SHELL046_RW_WORDS 2       /* md/mw 指定的读写个数 */
#define SHELL046_MW_VALUE 0x5A5A5A5A
#define SHELL046_MEM_INIT 0x11223344
#define SHELL046_ADDR_STR_LEN 32

static UINT32 g_shell046Mem[SHELL046_MEM_WORDS];

static INT32 TestShell046MdWithCount(const CHAR *addrStr)
{
    const CHAR *argvMd[3] = {"md", addrStr, "2"}; /* 2:读取的字数 */

    return (INT32)SystemMd(3, argvMd); /* 3:count of parameters */
}

static INT32 TestShell046MwWithCount(const CHAR *addrStr)
{
    const CHAR *argvMw[4] = {"mw", addrStr, "0x5a5a5a5a", "2"}; /* 2:写入的字数 */

    return (INT32)SystemMw(4, argvMw); /* 4:count of parameters */
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;
    INT32 mdRet;
    INT32 mwRet;
    INT32 infoRet;
    INT32 taskRet;
    CHAR addrStr[SHELL046_ADDR_STR_LEN] = {0};
#ifdef LOSCFG_BASE_IPC_SEM
    UINT32 semHandle = 0;
    UINT32 semRet;
#endif

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    for (loop = 0; loop < SHELL046_MEM_WORDS; loop++) {
        g_shell046Mem[loop] = SHELL046_MEM_INIT;
    }
    (VOID)snprintf_s(addrStr, sizeof(addrStr), sizeof(addrStr) - 1, "0x%x",
                     (UINT32)(UINTPTR)&g_shell046Mem[0]);

    /* F-Pos: md 指定读取个数 */
    mdRet = TestShell046MdWithCount(addrStr);

    /* F-Pos: mw 指定写入个数, 连续两个字被写入, 之后的字保持不变 */
    mwRet = TestShell046MwWithCount(addrStr);

#ifdef LOSCFG_BASE_IPC_SEM
    /* F-Pos: 存在使用中的信号量时, systeminfo 统计到它 */
    semRet = (UINT32)LOS_SemCreate(1, &semHandle);
    ICUNIT_ASSERT_EQUAL(semRet, LOS_OK, semRet);
    infoRet = OsShellCmdSystemInfo(0, NULL);
    (VOID)LOS_SemDelete(semHandle);
#endif

    /* F-Pos: task 不带参数时列出全部任务 */
    taskRet = OsShellCmdDumpTask(0, NULL);

    ICUNIT_ASSERT_EQUAL(mdRet, 0, mdRet);
    ICUNIT_ASSERT_EQUAL(mwRet, 0, mwRet);
    ICUNIT_ASSERT_EQUAL(g_shell046Mem[0], SHELL046_MW_VALUE, g_shell046Mem[0]);
    ICUNIT_ASSERT_EQUAL(g_shell046Mem[1], SHELL046_MW_VALUE, g_shell046Mem[1]);
    ICUNIT_ASSERT_EQUAL(g_shell046Mem[SHELL046_RW_WORDS], SHELL046_MEM_INIT,
                      g_shell046Mem[SHELL046_RW_WORDS]);
#ifdef LOSCFG_BASE_IPC_SEM
    ICUNIT_ASSERT_EQUAL(infoRet, 0, infoRet);
#endif
    ICUNIT_ASSERT_EQUAL(taskRet, LOS_OK, taskRet);

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell046
 * @tc.desc     验证命令的可选参数: md 指定读取个数; mw 指定写入个数且只写连续两个字;
 *              存在使用中的信号量时 systeminfo 正常统计; task 不带参数时列出全部任务
 */
VOID ItLosShell046(VOID)
{
    TEST_ADD_CASE("ItLosShell046", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
