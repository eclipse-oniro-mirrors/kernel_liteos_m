/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of the conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor that of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

#if (LOSCFG_SHELL == 1)
#include "shcmd.h"
#include "show.h"

/*
 * @tc.name      ItLosTrace047
 * @tc.desc      shell 命令注册表可见性自动化（5 条 trace 命令）。
 * @tc.coverage scenario: g_shellcmdAll 静态表注册生效 + help 可见性 + 未注册命令派发失败
 */

/* 用例简要描述: shell 命令注册表可见性自动化：OsShellInit 后遍历 cmdList 断言 5 条 trace 命令注册生效（各恰 1 条且 cmdType==CMD_TYPE_EX）、OsShellCmdHelp 直调可见、未注册命令 OsCmdExec 返回 OS_ERROR（command not found 路径的自动化等价物）
 * 【BUG_36 缺陷回归看护用例】trace shell 命令注册唯一性契约
 * 【现象】LOSCFG_KERNEL_TRACE=y 且 LOSCFG_SHELL=y 时每条 trace 命令注册 2 次，
 *   hitCnt==2 红灯（纯上游基座 qemu 实证 20261207，Errline:86 RetCode:0x2）
 * 【根因】kernel/extended/trace/los_trace.c(581-585) 与 shell/src/base/shcmd.c(119-123)
 *   同键 SHELLCMD_ENTRY 双注册（上游 7862d83a 与 ae40dd81 重叠遗留）
 * 【修复方向】los_trace.c 删除本套 5 条 SHELLCMD_ENTRY，以 shcmd.c 为唯一注册点
 * 【恢复方法】修复后把 bug_isolate.h 中 KERNEL_BUG_36_TRACE_SHELLCMD_DUP_REG 置 1
 *   （本仓已消解故已置 1；纯上游基座因宏缺失自动隔离）
 * 【关联】BUG_36 / 本地问题记录（问题记录/20261207_170318/问题.md）
 * 1) OsShellInit()(幂等, 确保命令表已建)断言 LOS_OK;
 * 2) OsCmdInfoGet() 遍历 cmdList: trace_start/trace_stop/trace_mask/trace_reset/trace_dump
 *    五键名各命中恰 1 条且 cmdType==CMD_TYPE_EX;
 * 3) OsShellCmdHelp(0, NULL) 直调返回 0;
 * 4) 构造 CmdParsed{CMD_TYPE_EX, "trace_nosuch"} 调 OsCmdExec——返回 OS_ERROR(未注册命令派发失败);
 * 5) 清理: 无副作用。 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    CmdModInfo *cmdInfo = NULL;
    LOS_DL_LIST *listNode = NULL;
    static const CHAR *traceKeys[] = { "trace_start", "trace_stop", "trace_mask", "trace_reset", "trace_dump" };
    UINT32 hitCnt[5] = {0}; /* 5: 与 traceKeys 对应 */
    UINT32 i;
    CmdParsed cmdParsed = {0};

    /* 步骤1: 幂等初始化命令表 */
    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 步骤2: 遍历 cmdList 统计 5 条 trace 命令 */
    cmdInfo = OsCmdInfoGet();
    ICUNIT_ASSERT_NOT_EQUAL(cmdInfo, NULL, 0);
    listNode = cmdInfo->cmdList.list.pstNext;
    while (listNode != &cmdInfo->cmdList.list) {
        CmdItemNode *itemNode = LOS_DL_LIST_ENTRY(listNode, CmdItemNode, list);
        if ((itemNode != NULL) && (itemNode->cmd != NULL)) {
            for (i = 0; i < 5; i++) { /* 5: 键名数 */
                if (strcmp(itemNode->cmd->cmdKey, traceKeys[i]) == 0) {
                    hitCnt[i]++;
                    ICUNIT_ASSERT_EQUAL((UINT32)itemNode->cmd->cmdType, (UINT32)CMD_TYPE_EX,
                                         itemNode->cmd->cmdType);
                }
            }
        }
        listNode = listNode->pstNext;
    }
    for (i = 0; i < 5; i++) {
        ICUNIT_ASSERT_EQUAL(hitCnt[i], 1, hitCnt[i]); /* 各恰 1 条 */
    }

    /* 步骤3: help 直调(控制台输出含 5 键名, 返回值层面断言) */
    ret = (UINT32)OsShellCmdHelp(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    /* 步骤4: 未注册命令派发失败(command not found 路径的自动化等价物) */
    cmdParsed.cmdType = CMD_TYPE_EX;
    (VOID)memset_s(cmdParsed.cmdKeyword, CMD_KEY_LEN, 0, CMD_KEY_LEN);
    (VOID)memcpy_s(cmdParsed.cmdKeyword, CMD_KEY_LEN, "trace_nosuch", strlen("trace_nosuch"));
    ret = OsCmdExec(&cmdParsed, NULL);
    ICUNIT_ASSERT_EQUAL(ret, OS_ERROR, ret);

    return LOS_OK;
}
#endif /* LOSCFG_SHELL */

VOID ItLosTrace047(VOID)
{
#if (LOSCFG_SHELL == 1)
    TEST_ADD_CASE("ItLosTrace047", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
