/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2023 Huawei Device Co., Ltd. All rights reserved.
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

#include "stdarg.h"
#include "los_arch.h"
#include "los_config.h"
#include "los_debug.h"
#include "los_memory_pri.h"
#include "los_mux.h"
#include "los_mux_pri.h"
#include "los_queue.h"
#include "los_queue_pri.h"
#include "los_sem.h"
#include "los_sem_pri.h"
#include "los_rwsem_pri.h"
#include "los_task_pri.h"
#include "los_init.h"
#include "los_task_pri.h"
#include "los_tick_pri.h"
#include "los_printf_pri.h"
#include "los_sched.h"
#include "securec.h"

#ifdef LOSCFG_BASE_CORE_SWTMR
#include "los_swtmr.h"
#include "los_swtmr_pri.h"
#endif

#ifdef LOSCFG_BASE_CORE_CPUP
#include "los_cpup_pri.h"
#endif
#include "los_sched_pri.h"

#ifdef LOSCFG_MEM_TASK_STAT
#include "los_memstat_pri.h"
#endif

#if (LOSCFG_PLATFORM_EXC == 1)
#include "los_exc_info.h"
#endif

#if (LOSCFG_BACKTRACE_TYPE != 0)
#include "los_backtrace_pri.h"
#endif

#ifdef LOSCFG_KERNEL_PM
#include "los_pm_pri.h"
#endif

#if (LOSCFG_DYNLINK == 1)
#include "los_dynlink.h"
#endif

#ifdef LOSCFG_KERNEL_DYNLOAD
extern UINT32 OsDynloadInit(VOID);
#endif

#ifdef LOSCFG_KERNEL_LMS
#include "los_lms_pri.h"
#endif

#ifdef LOSCFG_KERNEL_LMK
#include "los_lmk.h"
#endif

#ifdef LOSCFG_POSIX_PIPE_API
#include "pipe_impl.h"
#endif

#ifdef LOSCFG_KERNEL_SIGNAL
#include "los_signal_pri.h"
#endif

#ifdef LOSCFG_SECURE
#include "los_syscall.h"
#include "los_box.h"
#endif

#ifdef LOSCFG_FS_VFS
#include "vfs_operations.h"
#endif

__attribute__((section(".data.init"))) UINTPTR g_sys_mem_addr_end;

/* temp task blocks for booting procedure */
LITE_OS_SEC_BSS LosTaskCB                g_mainTask[LOSCFG_KERNEL_CORE_NUM];

/*
 * Kernel resource control blocks are kept in static storage instead of the system heap.
 * They are placed in .bss and zeroed by the startup code before LOS_KernelInit(), so no
 * explicit memset is needed. OsRegister() binds them to the module pointers.
 */
LITE_OS_SEC_BSS STATIC LosTaskCB g_taskCBArray[KERNEL_TSK_LIMIT + 1];
#ifdef LOSCFG_BASE_IPC_QUEUE
LITE_OS_SEC_BSS STATIC LosQueueCB g_allQueue[LOSCFG_BASE_IPC_QUEUE_LIMIT];
#endif
#ifdef LOSCFG_BASE_IPC_MUX
LITE_OS_SEC_BSS STATIC LosMuxCB g_allMux[LOSCFG_BASE_IPC_MUX_LIMIT];
#endif
#ifdef LOSCFG_BASE_IPC_SEM
LITE_OS_SEC_BSS STATIC LosSemCB g_allSem[LOSCFG_BASE_IPC_SEM_LIMIT];
#endif
#ifdef LOSCFG_BASE_IPC_RWSEM
LITE_OS_SEC_BSS STATIC OsRwsemCB g_allRwsem[LOSCFG_BASE_IPC_RWSEM_LIMIT];
#endif
#ifdef LOSCFG_BASE_CORE_SWTMR
LITE_OS_SEC_BSS STATIC LosSwtmrCB g_swtmrCBArray[LOSCFG_BASE_CORE_SWTMR_LIMIT];
#ifndef LOSCFG_BASE_CORE_SWTMR_IN_ISR
LITE_OS_SEC_BSS STATIC UINTPTR g_swtmrExpiryBuf[LOSCFG_KERNEL_CORE_NUM][LOSCFG_BASE_CORE_SWTMR_LIMIT];
#endif
#if !defined(LOSCFG_BASE_CORE_SWTMR_IN_ISR) && defined(LOSCFG_TASK_STACK_STATIC_ALLOCATION)
LITE_OS_SEC_BSS STATIC UINT8 g_swtmrTaskStack[LOSCFG_KERNEL_CORE_NUM][LOSCFG_BASE_CORE_TSK_SWTMR_STACK_SIZE]
    LITE_OS_ATTR_ALIGN(LOSCFG_STACK_POINT_ALIGN_SIZE);
#endif
#endif

VOID *OsGetMainTask(VOID)
{
    return (g_mainTask + ArchCurrCpuid());
}

LITE_OS_SEC_TEXT_INIT_LEVEL_ONE VOID OsSetMainTask(VOID)
{
    UINT32 i;
    for (i = 0; i < LOSCFG_KERNEL_CORE_NUM; i++) {
        g_mainTask[i].taskStatus = OS_TASK_STATUS_UNUSED;
        g_mainTask[i].taskId = LOSCFG_BASE_CORE_TSK_LIMIT;
        g_mainTask[i].priority = LOS_TASK_PRIORITY_LOWEST + 1;
        g_mainTask[i].taskName = "osMain";
#ifdef LOSCFG_KERNEL_HPL_TASK_LOCK_FREE
        g_mainTask[i].hpl = NULL;
#endif
    }
}

/*****************************************************************************
 Function    : LOS_Reboot
 Description : system exception, die in here, wait for watchdog.
 Input       : None
 Output      : None
 Return      : None
 *****************************************************************************/
LITE_OS_SEC_TEXT_INIT VOID LOS_Reboot(VOID)
{
    OsDoExcHook(EXC_REBOOT);
    ArchTaskExit();
}

LITE_OS_SEC_TEXT_INIT VOID LOS_Panic(const CHAR *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
#if (LOSCFG_KERNEL_PRINTF == 1)
    UartVprintf(fmt, ap);
#elif (LOSCFG_KERNEL_PRINTF == 2)
    vprintf(fmt, ap);
#elif (LOSCFG_KERNEL_PRINTF > 2)
    {
        CHAR buf[256];
        va_list apCopy;
        va_copy(apCopy, ap);
        INT32 len = vsnprintf_s(buf, sizeof(buf), sizeof(buf) - 1, fmt, apCopy);
        va_end(apCopy);
        if (len > 0) {
            HalConsoleOutput(LOG_MODULE_KERNEL, LOG_ERR_LEVEL, "%s", buf);
        }
    }
#endif
    va_end(ap);
    OsDoExcHook(EXC_PANIC);
#if (LOSCFG_BACKTRACE_TYPE != 0)
    LOS_BackTrace();
#endif
    ArchTaskExit();
}

LITE_OS_SEC_TEXT_INIT UINT32 LOS_Start(VOID)
{
    OsSchedStart();
    return LOS_OK;
}

/* ========================================================================== */
/* Initcall mechanism                                                         */
/* ========================================================================== */

#ifdef LOSCFG_MEM_TASK_STAT
/* extra 1 blocks is for extra temporary task */
TaskMemUsedInfo g_taskMemstats[LOSCFG_BASE_CORE_TSK_LIMIT + 1] = {0};
#endif

LITE_OS_SEC_TEXT_INIT STATIC UINT32 OsRegister(VOID)
{
#ifdef LOSCFG_BASE_CORE_SWTMR
#ifndef LOSCFG_BASE_CORE_SWTMR_IN_ISR
    UINT32 index;
#endif
#endif

#ifdef LOSCFG_MEM_TASK_STAT
    g_osTaskMemstats = g_taskMemstats;
#endif
    g_osTaskCBArray = g_taskCBArray;
#ifdef LOSCFG_BASE_IPC_QUEUE
    g_osAllQueue = g_allQueue;
#endif
#ifdef LOSCFG_BASE_IPC_MUX
    g_osAllMux = g_allMux;
#endif
#ifdef LOSCFG_BASE_IPC_SEM
    g_osAllSem = g_allSem;
#endif
#ifdef LOSCFG_BASE_IPC_RWSEM
    g_osAllRwsem = g_allRwsem;
#endif
#ifdef LOSCFG_BASE_CORE_SWTMR
    g_osSwtmrCBArray = g_swtmrCBArray;
#ifndef LOSCFG_BASE_CORE_SWTMR_IN_ISR
    for (index = 0; index < LOSCFG_KERNEL_CORE_NUM; index++) {
        g_percpu[index].expiryList.buf = g_swtmrExpiryBuf[index];
    }
#endif
#if !defined(LOSCFG_BASE_CORE_SWTMR_IN_ISR) && defined(LOSCFG_TASK_STACK_STATIC_ALLOCATION)
    for (index = 0; index < LOSCFG_KERNEL_CORE_NUM; index++) {
        g_osSwtmrTaskStack[index] = g_swtmrTaskStack[index];
    }
#endif
#endif
    return LOS_OK;
}

/* OsIpcInit: consolidate sem/mux/queue/rwsem init into one initcall */
LITE_OS_SEC_TEXT_INIT STATIC UINT32 OsIpcInit(VOID)
{
    UINT32 ret = LOS_OK;

#ifdef LOSCFG_BASE_IPC_SEM
    ret = OsSemInit();
    if (ret != LOS_OK) {
        return ret;
    }
#endif

#ifdef LOSCFG_BASE_IPC_MUX
    ret = OsMuxInit();
    if (ret != LOS_OK) {
        return ret;
    }
#endif

#ifdef LOSCFG_BASE_IPC_QUEUE
    ret = OsQueueInit();
    if (ret != LOS_OK) {
        PRINT_ERR("OsQueueInit error\n");
        return ret;
    }
#endif

#ifdef LOSCFG_BASE_IPC_RWSEM
    ret = OsRwsemInit();
    if (ret != LOS_OK) {
        PRINT_ERR("OsRwsemInit error\n");
        return ret;
    }
#endif

    return ret;
}
LOS_SYS_INIT(OsIpcInit, SYS_INIT_LEVEL_KERNEL, SYS_INIT_SYNC_2);

UINT32 OsArchInit(VOID)
{
    ArchInit();
    return LOS_OK;
}
LOS_SYS_INIT(OsArchInit, SYS_INIT_LEVEL_ARCH, SYS_INIT_SYNC_0);

#if (LOSCFG_KERNEL_INITCALL == 1)
/*
 * System init as follow level:
 *   level0: SYS_INIT_LEVEL_EARLY:  NONE
 *
 *   level1: SYS_INIT_LEVEL_AHEAD
 *      sync0: OsMemSystemInit
 *
 *   level2: SYS_INIT_LEVEL_ARCH:
 *      sync0: OsArchInit
 *      sync1: OsTickTimerInit
 *
 *   level3: SYS_INIT_LEVEL_KERNEL:
 *      sync0: OsTaskInit, OsTaskMonInit
 *      sync1: OsCpupInit,
 *      sync2: OsIpcInit
 *      sync3: OsSwtmrInit, OsIdleTaskCreate
 *
 *   level4: SYS_INIT_LEVEL_KERNEL_ADDITION:  NONE
 *
 *   level5: SYS_INIT_LEVEL_COMPONENT:  NONE
 *
 *   level6: SYS_INIT_LEVEL_APP:  NONE
 *
 *   level7: SYS_INIT_LEVEL_RESERVE:  NONE
 */
LITE_OS_SEC_TEXT_INIT UINT32 OsMain(VOID)
{
    UINT32 ret;
    SysInitcallFunc *func = NULL;

    PRINTK("Init using initcall.\n");

    for (func = __sysinitcall0_start; func < __sysinitcall_end; func++) {
        ret = (UINT32)(*func)();
        if (ret != LOS_OK) {
            PRINT_ERR("OsMain init err %u.\n", ret);
            return ret;
        }
    }
    return LOS_OK;
}
#else
LITE_OS_SEC_TEXT_INIT UINT32 OsMain(VOID)
{
    UINT32 ret;

    ret = OsMemSystemInit();
    if (ret != LOS_OK) {
        PRINT_ERR("OsMemSystemInit error %d\n", ret);
        return ret;
    }

    ArchInit();

    ret = OsTickTimerInit();
    if (ret != LOS_OK) {
        PRINT_ERR("OsTickTimerInit error! 0x%x\n", ret);
        return ret;
    }

    ret = OsTaskInit();
    if (ret != LOS_OK) {
        PRINT_ERR("OsTaskInit error\n");
        return ret;
    }

#ifdef LOSCFG_BASE_CORE_TSK_MONITOR
    ret = OsTaskMonInit();
    if (ret != LOS_OK) {
        return ret;
    }
#endif

#ifdef LOSCFG_BASE_CORE_CPUP
    ret = OsCpupInit();
    if (ret != LOS_OK) {
        PRINT_ERR("OsCpupInit error\n");
        return ret;
    }
#endif

    ret = OsIpcInit();
    if (ret != LOS_OK) {
        return ret;
    }

#ifdef LOSCFG_BASE_CORE_SWTMR
    ret = OsSwtmrInit();
    if (ret != LOS_OK) {
        PRINT_ERR("OsSwtmrInit error\n");
        return ret;
    }
#endif

    ret = OsIdleTaskCreate();
    if (ret != LOS_OK) {
        return ret;
    }

    return LOS_OK;
}
#endif

LITE_OS_SEC_TEXT_INIT UINT32 LOS_KernelInit(VOID)
{
    UINT32 ret;
    PRINTK("entering kernel init...\n");

    ret = OsRegister();
    if (ret != LOS_OK) {
        return ret;
    }

#if (LOSCFG_BACKTRACE_TYPE != 0)
    OsBackTraceInit();
#endif

#ifdef LOSCFG_KERNEL_LMS
    OsLmsInit();
#endif

    /* Run all initcall-registered functions in order */
    ret = OsMain();
    if (ret != LOS_OK) {
        return ret;
    }

    /* Non-kernel-base modules not migrated to initcall yet */
#ifdef LOSCFG_FS_VFS
    ret = OsVfsInit();
    if (ret != LOS_OK) {
        PRINT_ERR("OsVfsInit error\n");
        return ret;
    }
#endif

#ifdef LOSCFG_KERNEL_PM
    ret = OsPmInit();
    if (ret != LOS_OK) {
        PRINT_ERR("Pm init failed!\n");
        return ret;
    }
#endif

#ifdef LOSCFG_KERNEL_LMK
    OsLmkInit();
#endif

#if (LOSCFG_PLATFORM_EXC == 1)
    OsExcMsgDumpInit();
#endif

#if (LOSCFG_DYNLINK == 1)
    ret = LOS_DynlinkInit();
    if (ret != LOS_OK) {
        return ret;
    }
#endif

#ifdef LOSCFG_KERNEL_DYNLOAD
    ret = OsDynloadInit();
    if (ret != LOS_OK) {
        PRINT_ERR("Dynload init failed!\n");
        return ret;
    }
#endif

#ifdef LOSCFG_POSIX_PIPE_API
    ret = OsPipeInit();
    if (ret != LOS_OK) {
        PRINT_ERR("Pipe init failed!\n");
        return ret;
    }
#endif

#ifdef LOSCFG_KERNEL_SIGNAL
    ret = OsSignalInit();
    if (ret != LOS_OK) {
        PRINT_ERR("Signal init failed!\n");
        return ret;
    }
#endif

#ifdef LOSCFG_SECURE
    OsSyscallHandleInit();
    LOS_BoxStart();
#endif

    return LOS_OK;
}
