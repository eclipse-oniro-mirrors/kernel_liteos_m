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
 * STM32F407VET6 LiteOS-M minimal demo:
 * one task printing "helloworld" endlessly over USART1 (115200).
 */

#include <stdio.h>
#include "los_config.h"
#include "los_task.h"
#include "uart.h"
#ifdef LOSCFG_SHELL
#include "los_shell.h"
#include "shcmd.h"
#include "los_tables.h"
#endif
#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>
#include "spi_flash.h"
#include "los_fs.h"    /* fs *_alias prototypes + BOX mapping: alias
                         * spelling compiles in both worlds (BOX keeps *_alias;
                         * non-BOX falls back to the bare POSIX names) */
#endif
#ifdef LOSCFG_BASE_CORE_SWTMR
#include "los_swtmr.h"
#endif
/* Kernel-context baseline suite: each IPC header is pulled under its own
 * LOSCFG gate. */
#if (LOSCFG_BASE_IPC_MUX == 1)
#include "los_mux.h"
#endif
#if (LOSCFG_BASE_IPC_SEM == 1)
#include "los_sem.h"
#endif
#if (LOSCFG_BASE_IPC_QUEUE == 1)
#include "los_queue.h"
#endif
#include "los_memory.h"
#ifdef LOSCFG_BOX
#include "los_box_pri.h"
#include "boxes_conf.h"
#if (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event_sid.h"   /* LOS_EventCreate / LOS_EventWriteWithSId */
#endif
#endif

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
/* Storage bring-up: SPI NOR init + littlefs mount. First run on a
 * blank chip: no valid volume, so format once, then mount. Later
 * runs mount directly (probe). A write/read smoke proves the chain. */
static VOID StorageInit(VOID)
{
    const CHAR *path = "/flash/lfs_smoke.bin";
    UINT8 wbuf[32];
    UINT8 rbuf[32];
    UINT32 i;
    INT32 fd;
    INT32 n;
    INT32 bad = 0;

    if (spi_flash_init() != 0) {
        printf("storage: spi flash init FAILED\n");
        return;
    }
    if (SpiFlashLittlefsMount() != 0) {
        printf("storage: no valid littlefs image, formatting (first run)...\n");
        if (SpiFlashLittlefsFormat() != 0) {
            printf("storage: format FAILED\n");
            return;
        }
        if (SpiFlashLittlefsMount() != 0) {
            printf("storage: mount FAILED\n");
            return;
        }
    }

    for (i = 0; i < sizeof(wbuf); i++) {
        wbuf[i] = (UINT8)(i + 1U);
    }
    fd = open(path, O_RDWR | O_CREAT, 0644);
    if (fd < 0) {
        printf("littlefs smoke: open(w) FAILED\n");
        return;
    }
    if (write(fd, wbuf, sizeof(wbuf)) != (INT32)sizeof(wbuf)) {
        printf("littlefs smoke: write FAILED\n");
        bad++;
    }
    (VOID)close(fd);

    fd = open(path, O_RDONLY);
    if (fd < 0) {
        printf("littlefs smoke: open(r) FAILED\n");
        return;
    }
    n = read(fd, rbuf, sizeof(rbuf));
    (VOID)close(fd);
    if (n != (INT32)sizeof(rbuf)) {
        printf("littlefs smoke: short read (%d)\n", (int)n);
        bad++;
    } else {
        for (i = 0; i < sizeof(rbuf); i++) {
            if (rbuf[i] != wbuf[i]) {
                printf("littlefs smoke: data mismatch @%u\n", (unsigned int)i);
                bad++;
                break;
            }
        }
    }
    if (bad == 0) {
        printf("littlefs smoke: 32B write+readback OK\n");
    } else {
        printf("littlefs smoke: FAILED (%d)\n", (int)bad);
    }
}
#endif

#if defined(LOSCFG_DEMO_SHELL_CMDS) && defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
/* demo shell command: `mkfs` formats the littlefs volume and remounts it
 * (ht6553 demo form, the statfs liveness probe dropped - umount on a blank
 * board just fails). The POSIX fs cases moved to
 * testsuites/sample/kernel/fs (run through the kernel test framework). */
INT32 DemoShellCmdMkfs(INT32 argc, const CHAR **argv)
{
    (void)argc;
    (void)argv;
    (void)SpiFlashLittlefsUmount();     /* blank board: fails, that is fine */
    if (SpiFlashLittlefsFormat() != 0) {
        printf("mkfs: format FAILED\n");
        return -1;
    }
    if (SpiFlashLittlefsMount() != 0) {
        printf("mkfs: mount FAILED\n");
        return -1;
    }
    printf("mkfs: /flash reformatted and mounted\n");
    return 0;
}

SHELLCMD_ENTRY(demo_mkfs_shellcmd, CMD_TYPE_EX, "mkfs", XARGS,
               (CmdCallBackFunc)DemoShellCmdMkfs);
#endif /* DEMO_SHELL_CMDS && FS_VFS && FS_LITTLEFS */

VOID BoardAppInit(VOID);

#ifndef LOSCFG_TEST
static UINT32 g_helloworldTaskId;

static UINT32 HelloworldTask(UINT32 arg)
{
    (void)arg;
#ifdef LOSCFG_BOX
    /* Box init runs after the scheduler starts, so the first dispatched task is
     * always a kernel task; box entries enter user mode via PendSV INUSER. */
    UINT32 ret = OsBoxInit(g_userBoxCBArr, g_sysMemLayoutArr);
    if (ret != LOS_OK) {
        printf("OsBoxInit failed! ERROR: 0x%x\n", ret);
    }

#endif
    BoardAppInit();
    while (1) {
        printf("helloworld\n");
        (void)LOS_TaskDelay(1000);
    }
    return LOS_OK; /* never reached */
}
#endif /* !LOSCFG_TEST */

VOID BoardAppInit(VOID)
{
#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
    StorageInit();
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
    taskInitParam.uwStackSize = 0x1000;

    ret = LOS_TaskCreate(&g_helloworldTaskId, &taskInitParam);
    return ret;
}
#endif /* !LOSCFG_TEST */

LITE_OS_SEC_TEXT_INIT int main(void)
{
    UINT32 ret;

    UartInit();

#ifdef LOSCFG_BOX
    /* Enable FPU (CP10/CP11) BEFORE any task creation: task contexts are
     * created in the FPU frame shape and PendSV only saves/restores it when
     * CPACR is on (enabling later leaves a mismatched frame, PC=0 crash). */
    *(volatile UINT32 *)0xE000ED88 |= (0xFU << 20);

    /* FPCCR.ASPEN | LSPEN: automatic + lazy FP state preservation; the syscall
     * path relies on lazy (FPCCR.LSPACT stays pending across the graft). */
    *(volatile UINT32 *)0xE000EF34 |= (0x3U << 30);
    __DSB();
    __ISB();
#endif

    ret = LOS_KernelInit();
    if (ret != LOS_OK) {
        printf("LiteOS kernel init failed! ERROR: 0x%x\n", ret);
        goto EXIT;
    }

#if defined(LOSCFG_USE_SHELL)
    /* shell input first (mps2_an386 order): the RX IRQ must be live before
     * the shell task starts polling so the first keypress is never lost. */
    UartRxIrqRegister();
    ret = LosShellInit();
    if (ret != LOS_OK) {
        printf("LosShellInit failed! ERROR: 0x%x\n", ret);
    }
#endif

#ifdef LOSCFG_BOX
    /* Static MPU regions (R0-R2) + box slots; kernel runs via PRIVDEFENA.
     * OsBoxInit is deferred to HelloworldTask (first scheduled task is kernel). */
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
