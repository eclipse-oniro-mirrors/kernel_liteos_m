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

/* `ymodem <destPath>`：经控制台串口接收一个文件并存入 VFS。
 * 提示符出现后启动主机端发送（如 sb / ymodem_test.py）。
 *
 * 命令走运行时注册（osCmdReg），不进 shell 的静态命令表：这是场景构建专用的
 * 工具，关掉 LOSCFG_TEST_YMODEM 后 shell 侧不需要保留任何门控代码。 */

#include "shcmd.h"
#include "shell.h"      /* osCmdReg */
#include "show.h"       /* OsShellInit */
#include "los_init.h"   /* LOS_SYS_INIT */
#include "file_transfer.h"
#include "uart.h"
#include "los_printf.h"

STATIC INT32 OsShellCmdYmodem(INT32 argc, const CHAR **argv)
{
    INT32 ret;

    if (argc < 1) {
        PRINTK("usage: ymodem <destPath>\n");
        return 1;
    }
    PRINTK("ymodem: waiting for sender, will save to %s\n", argv[0]);
    UartRxFlush();                         /* 会话起点: 环内不应有陈旧字节 */
    ret = YmodemDownloadFile(argv[0]);
    UartRxFlush();                         /* 会话终点: 残留字节 (0x00 填充等) 会卡死 shell 排空 */
    return (ret == 0) ? 0 : 1;
}

/* 命令表在首次执行命令时才初始化，initcall 阶段注册前先调一次幂等的 OsShellInit。 */
UINT32 YmodemShellCmdRegister(VOID)
{
    (VOID)OsShellInit();
    return osCmdReg(CMD_TYPE_EX, "ymodem", XARGS, (CmdCallBackFunc)OsShellCmdYmodem);
}

STATIC UINT32 YmodemShellInit(VOID)
{
    (VOID)YmodemShellCmdRegister();
    return LOS_OK;
}
LOS_SYS_INIT(YmodemShellInit, SYS_INIT_LEVEL_COMPONENT, SYS_INIT_SYNC_0);
