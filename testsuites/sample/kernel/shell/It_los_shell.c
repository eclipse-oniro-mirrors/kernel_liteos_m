/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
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

/* RAM 盘挂载钩子(强符号由 ws63/hi3322 板级 ram_lfs_backend.c / 弱默认 posix_test.c 提供)。
 * ws63/hi3322: RamLfsSetBlocks 在 shell 域临时上调盘几何(具具需 ~22-40 数据块),
 * 每个 vfs 用例间新鲜重挂(清 tc12-15 残留孤儿块), 套件结束复位默认几何。 */
extern int TestFsVolumeEnsure(void);
extern int TestFsVolumeRelease(void);
#if defined(LOSCFG_PLATFORM_WS63_M) || defined(LOSCFG_PLATFORM_HI3322)
extern void RamLfsSetBlocks(unsigned int blocks);
#endif
#if defined(LOSCFG_FS_LITTLEFS)
#include "shcmd.h"
#include <fcntl.h>
#include <unistd.h>
#endif

VOID ItSuiteLosShell(VOID)
{
#if defined(LOSCFG_FS_LITTLEFS)
    (VOID)TestFsVolumeEnsure(); /* 48KB/22 数据块(后端默认几何), 每用例间新鲜重挂 */
#if defined(LOSCFG_FS_LITTLEFS)
    /* 预热 shell cp 的静态互斥锁 g_mutexCp: OsShellCmdDoCp 首次 lock 走 pthread
     * 静态锁懒初始化(LOS_MuxCreate), 一次性创建若落入首个 cp 用例(Shell014)
     * 的 ResLeak 窗口会被计为 mux 泄漏(误报, 与 los_resleak_test.c 预热段同一
     * 处置模式)。注意 DoCp 的 stat(src) 在加锁之前, 源文件必须真实存在才能
     * 走到 lock——临时建/拷/删一个最小文件完成预热。 */
    {
        INT32 pwFd = open("/littlefs/.prewarm_src", O_CREAT | O_RDWR, 0666);
        if (pwFd >= 0) {
            const CHAR *pwArgv[2] = {"/littlefs/.prewarm_src", "/littlefs/.prewarm_dst"};
            (VOID)close(pwFd);
            (VOID)OsShellCmdCp(2, pwArgv);
            (VOID)unlink("/littlefs/.prewarm_src");
            (VOID)unlink("/littlefs/.prewarm_dst");
        }
    }
#endif
#endif
#ifdef LOSCFG_SHELL_DMESG
    ItLosShell001();
    ItLosShell008(); /* dmesg 边界深化: 环绕读回一致性/LvSet-LvGet 往返/重装清零 */
#endif
#ifdef LOSCFG_SHELL_LK
    ItLosShell002();
    ItLosShell004();
    ItLosShell005();
    ItLosShell006(); /* osCmdReg 运行时注册+OsCmdExec 触发回调+help 直调 */
    ItLosShell007(); /* ExecCmdline 解析分发链: 带参/空行容错/command not found */
    ItLosShell009();
#endif
#if defined(LOSCFG_SHELL_LK) && defined(LOSCFG_SHELL_DMESG)
    ItLosShell003();
#endif
#ifdef LOSCFG_SHELL
    ItLosShell010(); /* VfsNormalizePath 直调全分支(纯字符串运算,双板) */
    ItLosShell016(); /* free/memusage 全参数分支 */
#endif
#if defined(LOSCFG_SHELL) && defined(LOSCFG_FS_VFS)
#if defined(LOSCFG_FS_LITTLEFS) && defined(KERNEL_BUG_32_SHELL_CDROOT_CWD) && (KERNEL_BUG_32_SHELL_CDROOT_CWD == 0)
    /* BUG 宏见 bug_isolate.h(KERNEL_BUG_32): 修复前不注册不执行(Shell012 EXIT 的
     * cd 无参回根失败残留坏 cwd, 本用例次轮 rmdir 断言连坐; hi3322 另有 Store
     * fault 崩板), 修复后置 1 恢复。隔离条件: 会注册执行 Shell012 的 littlefs 板
     * (qemu r2 实证同款 fail; 2026-11-28 由 CHIP_HI3322 扩围) */
#else
    ItLosShell011(); /* WS63: 无 littlefs 不注册 Shell012, 结构性免疫照常执行; 修复后置 1 恢复回归 */
#endif
#endif
#if defined(LOSCFG_SHELL) && defined(LOSCFG_FS_LITTLEFS)
#if defined(KERNEL_BUG_32_SHELL_CDROOT_CWD) && (KERNEL_BUG_32_SHELL_CDROOT_CWD == 0)
    /* BUG 宏见 bug_isolate.h(KERNEL_BUG_32): 修复前不注册不执行(cd 无参回根
     * opendir("/") 无挂载点匹配恒 ENOENT + 坏 cwd 上 ls 崩板(hi3322 Store
     * fault)/断言挂(qemu Errline 60)), 修复后置 1 恢复。外层 LOSCFG_FS_LITTLEFS
     * 已限定 littlefs 板, WS63 不进本段不受影响 */
#else
    ItLosShell012(); /* 修复后置 1 恢复回归 */
#endif
    (VOID)TestFsVolumeRelease(); /* 新鲜重挂: 清上一用例孤儿块(ws63 小盘几何) */
    (VOID)TestFsVolumeEnsure();
    ItLosShell013(); /* touch/cat/mkdir 成功与失败路径 */
    (VOID)TestFsVolumeRelease();
    (VOID)TestFsVolumeEnsure();
    ItLosShell014(); /* cp 全分支(含通配符/深路径/fd 耗尽) */
#if defined(LOSCFG_FS_LITTLEFS) && (defined(LOSCFG_PLATFORM_WS63_M) || defined(LOSCFG_PLATFORM_HI3322))
    /* ws63/hi3322 RAM 盘窗口扩容: Shell015 具具 17 个 mkdir(littlefs 每目录 2 块冗余
     * 元数据对): 2(超级/根)+2(tc15)+16*2=36 块 + 提交余量 > 默认 24 块(48KB),
     * 实测第 12 个 mkdir 即 ENOSPC(errno=28)。40 块(80KB)余量充足(两板同为
     * 2048B 块几何, hi3322 ~180KB 堆实测 80KB 级申请可满足); 套件结束
     * 复位默认几何(FS/stdio 域沿用 24 块, 堆预算见各板 ram_lfs_backend.c 头注)。 */
    RamLfsSetBlocks(40);
#endif
    (VOID)TestFsVolumeRelease();
    (VOID)TestFsVolumeEnsure();
    ItLosShell015(); /* rm/rmdir 全分支(含通配符矩阵/句柄耗尽/极限路径) */
#endif
#if defined(LOSCFG_SHELL) && defined(LOSCFG_SHELL_LK)
#if defined(KERNEL_BUG_27_SHELL_LOGFD_LEAK) && KERNEL_BUG_27_SHELL_LOGFD_LEAK == 1
    /* BUG 宏见 bug_isolate.h: 修复前隔离(不注册不执行), 修复后置 1 恢复 */
    ItLosShell017(); /* log 命令(CmdLog)全分支+根挂载 ls+LK/dmesg 联动(自包含) */
#endif
    ItLosShell018(); /* ExecCmdline 引号路径(命令名/含空格参数/单引号过滤) */
#endif
#if defined(LOSCFG_SHELL) && defined(LOSCFG_SHELL_DMESG)
    ItLosShell019(); /* dmesg 命令全选项 + 环形缓冲块写路径 */
#endif
#ifdef LOSCFG_SHELL
    ItLosShell020(); /* 框架辅助接口(OsCmdKeyShift/OsCmdParse/OsShellKey*) */
    ItLosShell021(); /* task 命令单参任务号分支(合法回溯/非数字/越界/掩码/双参) */
    ItLosShell022(); /* systeminfo 命令(无参打印资源用量/带参返回-1) */
    ItLosShell023(); /* md/mw 命令(内存读写往返一致性/无参防御) */
    ItLosShell024(); /* memcheck 命令(LOS_MemIntegrityCheck返回LOS_OK/带参防御) */
    ItLosShell025(); /* date 增强(+FORMAT格式化/-s设时/--help/无效时间防御) */
    ItLosShell026(); /* SHELLCMD_ENTRY 链接段表注册验证(命令在注册表中可找到) */
#ifdef LOSCFG_USE_SHELL
    ItLosShell027(); /* watch 命令(无参防御/--over无任务防御) */
#endif
    ItLosShell028(); /* Tab 命令补全(tas->task/fre->free/hel->help/zzz无匹配/NULL防御) */
    ItLosShell029(); /* 命令历史链表(OsShellCmdPush写入/ShellGetInputBuf FIFO读取/空链表返回NULL) */
    ItLosShell030(); /* shell 任务栈水位线测量(压载命令经真实管道执行,峰值余量断言) */
#ifdef LOSCFG_CMD_UNLOAD
    ItLosShell031(); /* 命令卸载(osCmdReg 注册/OsShellCmdDelete 删除/重注册净零) */
#endif
#ifdef LOSCFG_ENABLE_MAGICKEY
    ItLosShell032(); /* magic key(ctrl+r 开关/ctrl+z 帮助/ctrl+t 任务/ctrl+e 内存校验) */
#endif
    ItLosShell033(); /* SHELLCMD_ENTRY 使用者视角(外部源文件静态注册: 可查到/两条通道可执行/Tab 可补全) */
#if (LOSCFG_USE_SHELL == 1)
    ItLosShell034(); /* 行编辑(ShellCmdLineParse: 字符/退格/Tab 路由/方向键/超长边界/回车派发) */
    ItLosShell035(); /* 历史翻页(UP/DOWN 游标/去重/边界/环长淘汰) */
#if (LOSCFG_FS_VFS == 1) && defined(LOSCFG_FS_LITTLEFS)
    ItLosShell036(); /* Tab 文件名补全(唯一/多匹配/无匹配/目录/首 token) + date -r */
#endif
    ItLosShell037(); /* watch 生命周期(-c/-n 真实执行/--over 停止/非法选项/可再启动) */
    ItLosShell038(); /* 卸载/重初始化往返(OsShellDeinit→OsShellInit, 重建后可执行) */
#endif
    ItLosShell039(); /* date 的 -s 时间格式(hh:mm:ss/hh:mm/mm/dd/yyyy/mm)与参数边界 */
#if (LOSCFG_USE_SHELL == 1)
    ItLosShell040(); /* watch 标题时间戳/超长参数/-c 缺命令 */
#endif
#ifdef LOSCFG_SHELL_DMESG
    ItLosShell041(); /* dmesg 环形缓冲区回绕写入与尺寸限制 */
    ItLosShell048(); /* 未读日志全部读出后 dmesg 继续工作(读指针到达缓冲区末尾的回归用例) */
#endif
    ItLosShell042(); /* Tab 补全的命令名边界(行首空格/多个候选/重绘提示符) */
#ifdef LOSCFG_FS_LITTLEFS
    ItLosShell043(); /* Tab 补全的文件名边界(行尾空格/多个候选/行将满) */
#endif
    ItLosShell044(); /* 命令解析的边界输入(带引号的命令名/NULL/只含引号/只含空格) */
#ifdef LOSCFG_SHELL_LK
    ItLosShell045(); /* log 命令设置输出级别和模块级别 */
#endif
    ItLosShell046(); /* 命令的可选参数(md/mw 个数/有信号量时的 systeminfo/无参 task) */
#ifdef LOSCFG_FS_LITTLEFS
    ItLosShell047(); /* 文件系统相关的参数边界(超长路径/通配符拷贝多个源文件) */
#endif
#endif
#if defined(LOSCFG_FS_LITTLEFS)
    (VOID)TestFsVolumeRelease();
#if defined(LOSCFG_PLATFORM_WS63_M) || defined(LOSCFG_PLATFORM_HI3322)
    RamLfsSetBlocks(24); /* 复位 FS/stdio 域默认几何 */
#endif
#endif

}
