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
/* shmsg.c: the shell task sleeps on this event; the board's polling UART
 * has no RX interrupt, so ShellInputTask below feeds it. */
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
#endif
#ifdef LOSCFG_BASE_CORE_SWTMR
#include "los_swtmr.h"
#endif
/* The IPC/heap/box suites that used to live here moved to
 * testsuites/ (test.config builds). This demo keeps only the storage
 * bring-up plus the `fstest` / `mkfs` shell commands. */
#include "los_memory.h"
#ifdef LOSCFG_BOX
#include "los_box_pri.h"
#include "boxes_conf.h"
#endif

#ifdef LOSCFG_KERNEL_TEST
/* Test build: LosAppInit is provided by testsuites/src/osTest.c (creates the
 * IT_TST_INI task that runs the ICunit suites). The HelloworldTask demo -
 * including the OsBoxInit call - is compiled out; the box suites assert the
 * kernel-context bookkeeping that holds with or without boxes initialized. */
extern UINT32 LosAppInit(VOID);
#else /* !LOSCFG_KERNEL_TEST */
static UINT32 g_helloworldTaskId;

/* =====================================================================
 * SPI NOR flash read/write/erase self test (external 16MB on SPI2).
 *   1. erase one 4K sector
 *   2. verify the erased sector reads back 0xFF
 *   3. write a 512-byte pattern (spans two 256B pages)
 *   4. read it back and compare
 * The test sector sits at 1MB so sector 0 (potential boot data) is kept.
 * ===================================================================== */
static VOID SpiFlashTest(VOID)
{
    static uint8_t wbuf[512];
    static uint8_t rbuf[512];
    const UINT32 base = 0x00100000UL;
    const UINT32 tail = 0x00100000UL + SPI_FLASH_SECTOR_SIZE - sizeof(rbuf);
    UINT32 i;
    UINT32 bad = 0;

    /* 1. erase one 4K sector */
    if (spi_flash_erase(base, SPI_FLASH_SECTOR_SIZE) != 0) {
        printf("spi flash test: erase FAILED\n");
        return;
    }

    /* 2. erased sector must read 0xFF (check head and tail page) */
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

    /* 3. write a recognisable pattern across two pages */
    for (i = 0; i < sizeof(wbuf); i++) {
        wbuf[i] = (uint8_t)(i ^ 0x5AU);
    }
    if (spi_flash_write(base, wbuf, sizeof(wbuf)) != (int)sizeof(wbuf)) {
        printf("spi flash test: write FAILED\n");
        return;
    }

    /* 4. read back and compare */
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

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
/* =====================================================================
 * littlefs/VFS self test over the external SPI NOR ("/flash").
 *   1. mount (no auto-format); if the partition is invalid, format it
 *      explicitly once, then mount again
 *   2. mkdir + create file + write 512B
 *   3. reopen + read back + compare + stat size
 *   4. opendir/readdir must list the file
 *   5. umount + mount again, read back (persistence across remount)
 *   6. unlink + rmdir cleanup
 * ===================================================================== */
static VOID FsTest(VOID)
{
    static uint8_t wbuf[512];
    static uint8_t rbuf[512];
    const char *dirPath = "/flash/dir";
    const char *filePath = "/flash/dir/test.bin";
    struct stat st;
    struct dirent *de;
    DIR *dp;
    UINT32 i;
    UINT32 bad = 0;
    INT32 fd;
    INT32 n;
    INT32 found;

    /* Flash + VFS are brought up by StorageInit() at boot; the test must not
     * format or re-mount on its own. */
    (void)mkdir(dirPath, 0777);

    for (i = 0; i < sizeof(wbuf); i++) {
        wbuf[i] = (uint8_t)(i * 7U + 0x3DU);
    }

    fd = open(filePath, O_CREAT | O_RDWR | O_TRUNC, 0666);
    if (fd < 0) {
        printf("littlefs test: open(w) FAILED (errno %d)\n", errno);
        return;
    }
    n = write(fd, wbuf, sizeof(wbuf));
    if (n != (INT32)sizeof(wbuf)) {
        printf("littlefs test: write FAILED (%d)\n", n);
        bad++;
    }
    (void)close(fd);

    fd = open(filePath, O_RDONLY);
    if (fd < 0) {
        printf("littlefs test: open(r) FAILED (errno %d)\n", errno);
        return;
    }
    n = read(fd, rbuf, sizeof(rbuf));
    if (n != (INT32)sizeof(rbuf)) {
        printf("littlefs test: read FAILED (%d)\n", n);
        bad++;
    } else {
        for (i = 0; i < sizeof(rbuf); i++) {
            if (rbuf[i] != wbuf[i]) {
                printf("littlefs test: data mismatch @%u wr=0x%02x rd=0x%02x\n",
                       (unsigned int)i, wbuf[i], rbuf[i]);
                bad++;
                break;
            }
        }
    }
    (void)close(fd);

    /* lseek: seek into the middle of the file, read a slice back, then check
     * the offsets reported by SEEK_CUR / SEEK_END. */
    fd = open(filePath, O_RDONLY);
    if (fd < 0) {
        printf("littlefs test: open(lseek) FAILED (errno %d)\n", errno);
        bad++;
    } else {
        UINT32 seekOff = 128U;
        uint8_t mid[64];

        if (lseek(fd, (off_t)seekOff, SEEK_SET) != (off_t)seekOff) {
            printf("littlefs test: lseek(SEEK_SET) FAILED (errno %d)\n", errno);
            bad++;
        } else if (read(fd, mid, sizeof(mid)) != (INT32)sizeof(mid)) {
            printf("littlefs test: read after lseek FAILED (errno %d)\n", errno);
            bad++;
        } else {
            for (i = 0; i < sizeof(mid); i++) {
                if (mid[i] != wbuf[seekOff + i]) {
                    printf("littlefs test: lseek data mismatch @%u wr=0x%02x rd=0x%02x\n",
                           (unsigned int)(seekOff + i), wbuf[seekOff + i], mid[i]);
                    bad++;
                    break;
                }
            }
        }
        if (lseek(fd, 0, SEEK_CUR) != (off_t)(seekOff + sizeof(mid))) {
            printf("littlefs test: lseek(SEEK_CUR) FAILED (errno %d)\n", errno);
            bad++;
        }
        if (lseek(fd, 0, SEEK_END) != (off_t)sizeof(wbuf)) {
            printf("littlefs test: lseek(SEEK_END) FAILED (errno %d)\n", errno);
            bad++;
        }
        (void)close(fd);
    }

    if ((stat(filePath, &st) != 0) || (st.st_size != (off_t)sizeof(wbuf))) {
        printf("littlefs test: stat FAILED (errno %d size %d)\n",
               errno, (int)st.st_size);
        bad++;
    }

    /* access: the file exists and is readable/writable (created with 0666),
     * a missing path must be reported as nonexistent. */
    if ((access(filePath, F_OK) != 0) || (access(filePath, R_OK) != 0) ||
        (access(filePath, W_OK) != 0)) {
        printf("littlefs test: access FAILED (errno %d)\n", errno);
        bad++;
    }
    if (access("/flash/dir/nope", F_OK) == 0) {
        printf("littlefs test: access reported a missing file\n");
        bad++;
    }

    found = 0;
    dp = opendir(dirPath);
    if (dp == NULL) {
        printf("littlefs test: opendir FAILED (errno %d)\n", errno);
        bad++;
    } else {
        while ((de = readdir(dp)) != NULL) {
            if (strcmp(de->d_name, "test.bin") == 0) {
                found = 1;
            }
        }
        (void)closedir(dp);
    }
    if (found == 0) {
        printf("littlefs test: readdir did not list test.bin\n");
        bad++;
    }

    /* Persistence: the file must survive an umount/mount cycle. */
    if ((SpiFlashLittlefsUmount() != 0) || (SpiFlashLittlefsMount() != 0)) {
        printf("littlefs test: remount FAILED\n");
        bad++;
    } else {
        fd = open(filePath, O_RDONLY);
        if (fd < 0) {
            printf("littlefs test: reopen after remount FAILED (errno %d)\n", errno);
            bad++;
        } else {
            n = read(fd, rbuf, sizeof(rbuf));
            if (n != (INT32)sizeof(rbuf)) {
                bad++;
            } else {
                for (i = 0; i < sizeof(rbuf); i++) {
                    if (rbuf[i] != wbuf[i]) {
                        bad++;
                        break;
                    }
                }
            }
            (void)close(fd);
        }
    }

    (void)unlink(filePath);
    (void)rmdir(dirPath);

    if (bad != 0U) {
        printf("littlefs test: FAIL (%u)\n", bad);
    } else {
        printf("littlefs test: PASS\n");
    }
}
#endif /* LOSCFG_FS_VFS && LOSCFG_FS_LITTLEFS */

#ifdef LOSCFG_DEMO_SHELL_CMDS
INT32 DemoShellCmdFstest(INT32 argc, const CHAR **argv)
{
    (void)argc;
    (void)argv;
    SpiFlashTest();
#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
    FsTest();
#endif
    return 0;
}
#endif /* LOSCFG_DEMO_SHELL_CMDS */

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
#ifdef LOSCFG_DEMO_SHELL_CMDS
#include <sys/statfs.h>
/* `mkfs`: format the littlefs partition (and mount it again) on demand.
 * Boot never auto-formats, so a blank or damaged volume is only wiped when
 * the user asks for it - which is what a fresh board needs once. */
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

/* Storage bring-up: flash init + VFS mount belong to app init, NOT to the
 * test commands - `fstest` only exercises read/write/readdir on a mounted
 * VFS. No auto-format: an invalid partition stays unmounted. */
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

/* Boot recovery window: stay idle this long before any initialisation. A bad
 * image then always leaves a gap in which the debugger can attach, halt and
 * reflash over SWD; the port is only at risk once user code starts
 * reconfiguring pins. Restore path for the /RST-pin-not-wired board. */
#define BOOT_RECOVERY_WINDOW_MS 5000U

static UINT32 HelloworldTask(UINT32 arg)
{
    (void)arg;
    /* Say so before idling: this is the window in which a broken image can be
     * halted and reflashed over SWD. Set the macro to 0 to disable. */
    printf("boot: %us recovery window, waiting...\n", (unsigned int)(BOOT_RECOVERY_WINDOW_MS / 1000U));
    (void)LOS_TaskDelay(BOOT_RECOVERY_WINDOW_MS);
    printf("boot: go\n");
#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)
    /* Mount storage BEFORE the shell starts: the first prompt must appear only
     * once /flash is available, so `ls`/`cd` do not race the mount. */
    StorageInit();
#endif
    /* RTC：板上 32.768kHz 晶振不起振，改用 HSE(24MHz)/732 作为 RTC 时钟，
     * 并把 RTC 注册为 POSIX 时间源（date/gettimeofday 直接读 RTC）。 */
    (void)RtcInit();
#ifdef LOSCFG_SHELL
    /* Static stacks, created before OsBoxInit: the dynamic-stack create in
     * this BOX build failed (TSK_NO_MEMORY / TSK_PTR_NULL). */
    (void)ShellStart();
#endif
#ifdef LOSCFG_BOX
    /* Box init runs AFTER the scheduler has started (LOS_BoxInit is itself a
     * syscall), so the first task ever dispatched by the scheduler is always
     * a KERNEL task - ArchStartToRun has no user-task branch. The box entry
     * tasks created here enter user mode through the normal PendSV INUSER
     * path, exactly like every later user task. */
    UINT32 ret = OsBoxInit(g_userBoxCBArr, g_sysMemLayoutArr);
    if (ret != LOS_OK) {
        printf("OsBoxInit failed! ERROR: 0x%x\n", ret);
    }

    /* Default demo: no self tests here. The box entries only print a 60s
     * heartbeat; the suites (kernel IPC/heap/swtmr, storage, box user) are
     * shell commands now (`selftest`, `fstest`, ...). */
#endif

    /* Application idle loop: the demo's only periodic output is the box
     * heartbeats, printed by the box entries themselves. */
    while (1) {
        (void)LOS_TaskDelay(10000);
    }
    return LOS_OK; /* never reached */
}

#ifdef LOSCFG_SHELL
/* Wake the shell task when UART RX has data. The shell reads bytes through
 * UartGetc() and blocks on g_shellInputEvent first, so a polling feeder is
 * enough without adding an RX interrupt to the UART driver. */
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

    /*
     * Static stacks: LOS_TaskCreate (dynamic stack from the system heap)
     * returned TSK_NO_MEMORY/TSK_PTR_NULL on this BOX build, while the
     * static kernel path works.
     */
    param.pfnTaskEntry = (TSK_ENTRY_FUNC)ShellTaskEntry;
    /* Keep the shell BELOW the prio-0 box demo entries: those demos'
     * self tests (condvar / task-query) depend on the entry task being the
     * highest-priority task, and lowering it makes them FAIL. The shell
     * therefore only runs in the windows where the box loops block, which
     * is fine for interactive input. */
    param.usTaskPrio = LOSCFG_SHELL_PRIO;
    param.pcName = "ShellTask";
    param.uwStackSize = SHELL_TASK_STACK;
    /* 3rd arg is the stack BASE (low address), not the top: the kernel
     * memsets stackSize bytes from there and derives the top itself. */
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

UINT32 LosAppInit(VOID)
{
    UINT32 ret;
    TSK_INIT_PARAM_S taskInitParam = {0};

    taskInitParam.pfnTaskEntry = (TSK_ENTRY_FUNC)HelloworldTask;
    taskInitParam.usTaskPrio = 5;
    taskInitParam.pcName = "HelloworldTask";
    /* 0x3000: the littlefs/VFS self test adds a deep call chain
     * (VFS -> lfs_adapter -> lfs_format/commit) on top of the kernel
     * baseline suite; 0x1000 overflowed the stack during the first
     * littlefs format (imprecise HardFault). */
    taskInitParam.uwStackSize = 0x3000;

    ret = LOS_TaskCreate(&g_helloworldTaskId, &taskInitParam);
    return ret;
}
#endif /* !LOSCFG_KERNEL_TEST */

LITE_OS_SEC_TEXT_INIT int main(void)
{
    UINT32 ret;

    UartInit();

#ifdef LOSCFG_BOX
    /* Enable FPU (CP10/CP11 full access) BEFORE any task creation:
     * task contexts are always created in the FPU shape ([d8-d15 64B]
     * [r4-r12 36B][HW frame][FP area 72B], see ArchTaskStackInit), and
     * PendSV only saves/restores that shape when CPACR is on. Enabling
     * it later would leave the created contexts and the switch layout
     * disagreeing (first restore misreads the frame, PC=0 crash). */
    *(volatile UINT32 *)0xE000ED88 |= (0xFU << 20);

    /* FPCCR.ASPEN | FPCCR.LSPEN: automatic + lazy FP state preservation.
     * Lazy is what the syscall path relies on (FPCCR.LSPACT stays pending
     * across the graft, so S0-S15/FPSCR are never written); automatic
     * stacking is what gives every FPCA=1 task an extended frame. */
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
    /* Static MPU regions (R0-R2) + box slots armed + SVC vector hook.
     * Kernel keeps running through the PRIVDEFENA background map.
     * OsBoxInit moved into HelloworldTask (after the scheduler starts):
     * the first scheduled task must be a kernel task (see HelloworldTask). */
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
