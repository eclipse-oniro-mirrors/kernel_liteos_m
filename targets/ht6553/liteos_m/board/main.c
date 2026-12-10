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

/*
 * HT6553 (Hi-Trend Tech) LiteOS-M minimal demo:
 * boxA/boxB heartbeat over the UART1 console (PC.0/PC.1, 115200) and the
 * littlefs storage bring-up.
 */

#include <stdio.h>
#include "los_config.h"
#include "los_task.h"
#include "rtc.h"
#include "spi_flash.h"
#include "uart.h"
#ifdef LOSCFG_SHELL
#include "los_event.h"
/* Shell task sleeps on this event; the polling UART has no RX IRQ. */
extern EVENT_CB_S g_shellInputEvent;
extern VOID ShellTaskEntry(VOID);
static UINT32 ShellStart(VOID);

/* Static stacks for the shell + input feeder tasks (see ShellStart). */
#define SHELL_TASK_STACK        0x3000
static UINT8 g_shellStack[SHELL_TASK_STACK] __attribute__((aligned(8)));
static UINT8 g_shellInputStack[0x400] __attribute__((aligned(8)));
#endif
#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>
#include "los_fs.h"    /* fs *_alias prototypes + BOX mapping: alias
                         * spelling compiles in both worlds (BOX keeps *_alias;
                         * non-BOX falls back to the bare POSIX names) */
#endif
#ifdef LOSCFG_BASE_CORE_SWTMR
#include "los_swtmr.h"
#endif
#include "los_memory.h"
#ifdef LOSCFG_BOX
#include "los_box_pri.h"
#include "boxes_conf.h"
#endif

#ifdef LOSCFG_DEMO_SHELL_CMDS
/* SPI NOR flash self test; test sector at 1MB so sector 0 (boot data) is kept. */
static VOID SpiFlashTest(VOID)
{
    static uint8_t wbuf[512];
    static uint8_t rbuf[512];
    const UINT32 base = 0x00100000UL;
    const UINT32 tail = 0x00100000UL + SPI_FLASH_SECTOR_SIZE - sizeof(rbuf);
    UINT32 i;
    UINT32 bad = 0;

    if (spi_flash_erase(base, SPI_FLASH_SECTOR_SIZE) != 0) {
        printf("spi flash test: erase FAILED\n");
        return;
    }

    (void)spi_flash_read(base, rbuf, sizeof(rbuf));
    for (i = 0; i < sizeof(rbuf); i++) {
        if (rbuf[i] != 0xFFU) {
            printf("spi flash test: erase check FAIL @0x%x = 0x%02x\n",
                   (unsigned int)(base + i), rbuf[i]);
            bad++;
            break;
        }
    }
    (void)spi_flash_read(tail, rbuf, sizeof(rbuf));
    for (i = 0; i < sizeof(rbuf); i++) {
        if (rbuf[i] != 0xFFU) {
            printf("spi flash test: erase tail check FAIL @0x%x = 0x%02x\n",
                   (unsigned int)(tail + i), rbuf[i]);
            bad++;
            break;
        }
    }

    for (i = 0; i < sizeof(wbuf); i++) {
        wbuf[i] = (uint8_t)(i ^ 0x5AU);
    }
    if (spi_flash_write(base, wbuf, sizeof(wbuf)) != (int)sizeof(wbuf)) {
        printf("spi flash test: write FAILED\n");
        return;
    }

    if (spi_flash_read(base, rbuf, sizeof(rbuf)) != (int)sizeof(rbuf)) {
        printf("spi flash test: read FAILED\n");
        return;
    }
    for (i = 0; i < sizeof(rbuf); i++) {
        if (rbuf[i] != wbuf[i]) {
            printf("spi flash test: data mismatch @0x%x wr=0x%02x rd=0x%02x\n",
                   (unsigned int)(base + i), wbuf[i], rbuf[i]);
            bad++;
            break;
        }
    }

    if (bad != 0U) {
        printf("spi flash test: FAIL (%u)\n", bad);
    }
}
#endif /* LOSCFG_DEMO_SHELL_CMDS */


#ifdef LOSCFG_DEMO_SHELL_CMDS
#include "shcmd.h"    /* SHELLCMD_ENTRY: fstest is registered board-side
                       * (the shared cmd table in shcmd.c carries mkfs only,
                       * and stm no longer has this command at all). */
#include "los_tables.h"   /* LOS_HAL_TABLE_ENTRY used by SHELLCMD_ENTRY */
INT32 DemoShellCmdFstest(INT32 argc, const CHAR **argv)
{
    (void)argc;
    (void)argv;
    /* Raw SPI flash probe only: the POSIX fs cases moved to
     * testsuites/sample/kernel/fs (kernel test framework). */
    SpiFlashTest();
    return 0;
}
SHELLCMD_ENTRY(demo_fstest_shellcmd, CMD_TYPE_EX, "fstest", XARGS,
               (CmdCallBackFunc)DemoShellCmdFstest);
#endif /* LOSCFG_DEMO_SHELL_CMDS */

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
#ifdef LOSCFG_DEMO_SHELL_CMDS
#include <sys/statfs.h>
/* `mkfs`: format the littlefs partition and remount it (boot never auto-formats). */
INT32 DemoShellCmdMkfs(INT32 argc, const CHAR **argv)
{
    struct statfs sfs;

    (void)argc;
    (void)argv;

    /* A blank board is not mounted; only umount a live volume. */
    if (statfs("/flash", &sfs) == 0) {
        (void)SpiFlashLittlefsUmount();
    }
    if (SpiFlashLittlefsFormat() != 0) {
        printf("mkfs: format FAILED\n");
        return -1;
    }
    if (SpiFlashLittlefsMount() != 0) {
        printf("mkfs: mount FAILED\n");
        return -1;
    }
    printf("mkfs: /flash formatted and mounted\n");
    return 0;
}
#endif /* LOSCFG_DEMO_SHELL_CMDS */

/* Storage bring-up: flash init + VFS mount belong to app init. No auto-format. */
static VOID StorageInit(VOID)
{
    if (spi_flash_init() != 0) {
        printf("storage: spi flash init FAILED\n");
        return;
    }
    if (SpiFlashLittlefsMount() != 0) {
        printf("storage: littlefs mount FAILED (partition not formatted)\n");
    }
}
#endif

VOID BoardAppInit(VOID);

#ifndef LOSCFG_TEST
static UINT32 g_helloworldTaskId;

/* Boot recovery window: idle before init so a bad image can be reflashed over SWD (/RST unwired). */
#define BOOT_RECOVERY_WINDOW_MS 5000U

static UINT32 HelloworldTask(UINT32 arg)
{
    (void)arg;
    printf("boot: %us recovery window, waiting...\n", (unsigned int)(BOOT_RECOVERY_WINDOW_MS / 1000U));
    (void)LOS_TaskDelay(BOOT_RECOVERY_WINDOW_MS);
    printf("boot: go\n");
    BoardAppInit();
#ifdef LOSCFG_BOX
    /* Box init runs after the scheduler starts, so the first dispatched task is a kernel task. */
    UINT32 ret = OsBoxInit(g_userBoxCBArr, g_sysMemLayoutArr);
    if (ret != LOS_OK) {
        printf("OsBoxInit failed! ERROR: 0x%x\n", ret);
    }

#endif

    while (1) {
        (void)LOS_TaskDelay(10000);
    }
    return LOS_OK; /* never reached */
}
#endif /* !LOSCFG_TEST */

#ifdef LOSCFG_SHELL
/* 兜底唤醒: RX 中断已负责唤醒 shell 任务, 这里只作为中断异常的冗余路径
 * (不读字节, 仅在有数据时置事件位)。 */
static UINT32 ShellInputTask(UINT32 arg)
{
    (void)arg;
    while (1) {
        if (UartRxReady()) {
            (void)LOS_EventWrite(&g_shellInputEvent, 0x1U);
        }
        (void)LOS_TaskDelay(5);
    }
    return LOS_OK;
}

static UINT32 ShellStart(VOID)
{
    TSK_INIT_PARAM_S param = {0};
    UINT32 tid = 0;
    UINT32 ret;

    if (LOS_EventInit(&g_shellInputEvent) != LOS_OK) {
        return -1;
    }

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)ShellTaskEntry;
    /* Shell stays BELOW the prio-0 box demo entries (their tests need the highest prio). */
    param.usTaskPrio = LOSCFG_SHELL_PRIO;
    param.pcName = "ShellTask";
    param.uwStackSize = SHELL_TASK_STACK;
    /* 3rd arg is the stack BASE (low address), not the top. */
    ret = LOS_TaskCreateStatic(&tid, &param, (VOID *)g_shellStack);
    if (ret != LOS_OK) {
        printf("shell task create failed: 0x%x\n", ret);
        return ret;
    }

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)ShellInputTask;
    /* One notch above the shell so a pending byte wakes it first. */
    param.usTaskPrio = LOSCFG_SHELL_PRIO - 1;
    param.pcName = "ShellInput";
    param.uwStackSize = sizeof(g_shellInputStack);
    ret = LOS_TaskCreateStatic(&tid, &param, (VOID *)g_shellInputStack);
    if (ret != LOS_OK) {
        printf("shell input task create failed: 0x%x\n", ret);
        return ret;
    }
    return LOS_OK;
}
#endif /* LOSCFG_SHELL */

/* Board bring-up shared by the scenario app entry and the UTS test entry. */
VOID BoardAppInit(VOID)
{
#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
    StorageInit();
#endif
    (void)RtcInit();
#ifdef LOSCFG_SHELL
    UartRxIrqRegister();
    (void)ShellStart();
#endif
}

#ifndef LOSCFG_TEST
UINT32 LosAppInit(VOID)
{
    UINT32 ret;
    TSK_INIT_PARAM_S taskInitParam = {0};

    taskInitParam.pfnTaskEntry = (TSK_ENTRY_FUNC)HelloworldTask;
    taskInitParam.usTaskPrio = 5;
    taskInitParam.pcName = "HelloworldTask";
    /* 0x3000: littlefs/VFS test call chain needs it (0x1000 overflowed). */
    taskInitParam.uwStackSize = 0x3000;

    ret = LOS_TaskCreate(&g_helloworldTaskId, &taskInitParam);
    return ret;
}
#endif /* !LOSCFG_TEST */

LITE_OS_SEC_TEXT_INIT int main(void)
{
    UINT32 ret;

    UartInit();

#ifdef LOSCFG_BOX
    /* Enable FPU (CP10/CP11) BEFORE task creation: contexts are built in the FPU
     * frame shape and PendSV only saves/restores it when CPACR is on. */
    *(volatile UINT32 *)0xE000ED88 |= (0xFU << 20);

    /* FPCCR.ASPEN | LSPEN: automatic + lazy FP state preservation (syscall path relies on it). */
    *(volatile UINT32 *)0xE000EF34 |= (0x3U << 30);
    __DSB();
    __ISB();
#endif

    ret = LOS_KernelInit();
    if (ret != LOS_OK) {
        printf("LiteOS kernel init failed! ERROR: 0x%x\n", ret);
        goto EXIT;
    }

#ifdef LOSCFG_BOX
    /* Static MPU regions (R0-R2) + box slots + SVC vector hook; kernel uses PRIVDEFENA background. */
    MpuLayoutInit();
#endif

    ret = LosAppInit();
    if (ret != LOS_OK) {
        printf("LosAppInit failed! ERROR: 0x%x\n", ret);
    }

    LOS_Start();

EXIT:
    while (1) {
        __asm volatile("wfi");
    }
}
