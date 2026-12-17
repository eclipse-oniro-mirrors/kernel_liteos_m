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

#ifndef _OSTEST_H
#define _OSTEST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "iCunit.h"
#include "bug_isolate.h" /* BUG 隔离宏顶层统一引入: 全部测试翻译单元可见, 勿在各文件散落引用 */

#include "los_debug.h"
#include "los_config.h"

#include "los_interrupt.h"
#include "los_arch_interrupt.h"
#include "los_task_pri.h"
#include "los_sem.h"
#include "los_event.h"
#include "los_memory.h"
#include "los_queue.h"
#if (LOSCFG_BASE_CORE_CPUP == 1)
#include "los_cpup.h"
#endif
#include "los_tick.h"
#include "los_swtmr_pri.h"
#include "los_mux.h"
#include "securec.h"
#include "securectype.h"
#include "test_common.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

#define PRINTF(fmt, args...) \
    do {                     \
        PRINTK(fmt, ##args); \
    } while (0)

#define LITEOS_BASE_TEST 1

#ifndef LOS_KERNEL_TEST_FULL
#define LOS_KERNEL_TEST_FULL  0
#endif
#ifndef LOS_KERNEL_TEST_MANUAL
#define LOS_KERNEL_TEST_MANUAL 0
#endif
#ifndef LOS_KERNEL_ATOMIC_TEST
#define LOS_KERNEL_ATOMIC_TEST 1
#endif
/* The per-suite macros below are #ifndef-protected so testsuites/BUILD.gn can
 * compile a single suite out (kernel suite selection, Kconfig TEST_KERNEL_*):
 * the build injects LOS_KERNEL_*_TEST=0 into every test TU, which drops the
 * suite entry call from TestKernel() AND the per-case blocks inside the suite
 * lists. With no define injected the defaults below apply - an all-on build
 * is byte-identical to a tree without this mechanism. */
#ifndef LOS_KERNEL_CORE_TASK_TEST
#define LOS_KERNEL_CORE_TASK_TEST 1
#endif
#ifndef LOS_KERNEL_IPC_MUX_TEST
#define LOS_KERNEL_IPC_MUX_TEST 1
#endif
#ifndef LOS_KERNEL_IPC_SEM_TEST
#define LOS_KERNEL_IPC_SEM_TEST 1
#endif
#ifndef LOS_KERNEL_IPC_EVENT_TEST
#define LOS_KERNEL_IPC_EVENT_TEST 1
#endif
#ifndef LOS_KERNEL_IPC_QUEUE_TEST
#define LOS_KERNEL_IPC_QUEUE_TEST 1
#endif
#ifndef LOS_KERNEL_CORE_SWTMR_TEST
#define LOS_KERNEL_CORE_SWTMR_TEST 1
#endif
#ifndef LOS_KERNEL_HWI_TEST
#define LOS_KERNEL_HWI_TEST 1
#endif
#ifndef LOS_KERNEL_HWI_SUITE_TEST
/* The dedicated hwi suite is separable from the ISR-context cases inside the
 * IPC suites (queue_isr, event 023/024/038 gate on LOS_KERNEL_HWI_TEST): a
 * board can run those while excluding ItSuiteLosHwi itself. */
#define LOS_KERNEL_HWI_SUITE_TEST LOS_KERNEL_HWI_TEST
#endif
#ifndef LOS_KERNEL_FS_TEST
#define LOS_KERNEL_FS_TEST 1
#endif
#ifndef LOS_KERNEL_MEM_TEST
#define LOS_KERNEL_MEM_TEST 1
#endif
#if (LOSCFG_BASE_CORE_CPUP == 1)
#define LOS_KERNEL_CORE_CPUP_TEST 1
#else
#define LOS_KERNEL_CORE_CPUP_TEST 0
#endif
#define LOS_KERNEL_DYNLINK_TEST 0
/* DSO test images are generated at build time; suite runs on AARCH32/RISC-V only. */
#if (LOSCFG_KERNEL_DYNLOAD == 1) && (defined(LOSCFG_ARCH_ARM_AARCH32) || defined(LOSCFG_ARCH_RISCV))
#define LOS_KERNEL_DYNLOAD_TEST 1
#else
#define LOS_KERNEL_DYNLOAD_TEST 0
#endif
#define LOS_KERNEL_TICKLESS_TEST 0
#if (LOSCFG_KERNEL_PM == 1)
#define LOS_KERNEL_PM_TEST 1
#else
#define LOS_KERNEL_PM_TEST 0
#endif
#ifdef LOSCFG_KERNEL_HPL
#define LOS_KERNEL_HPL_TEST 1
#else
#define LOS_KERNEL_HPL_TEST 0
#endif
#ifdef LOSCFG_KERNEL_LMS
#define LOS_KERNEL_LMS_TEST 1
#else
#define LOS_KERNEL_LMS_TEST 0
#endif
#define LOS_KERNEL_LMK_TEST 0
#ifndef LOS_KERNEL_SIGNAL_TEST
/* ArchSignalContextInit 仅 ARM 架构实现（cortex-m 各变体 + cortex_a_r/context.c）；
 * riscv/csky/xtensa 无实现，kernel signal 组件在这些架构上链接即断（此前靠
 * --gc-sections 裁剪掩盖），故 signal 测试套件默认仅 ARM 板注册执行；
 * 且内核 signal 组件关闭（LOSCFG_KERNEL_SIGNAL=n）时测试库不参与链接，注册必须同步关闭；
 * 板级可预定义 LOS_KERNEL_SIGNAL_TEST 覆盖默认值 */
#if defined(LOSCFG_ARCH_ARM) && (LOSCFG_KERNEL_SIGNAL == 1)
#define LOS_KERNEL_SIGNAL_TEST 1
#else
#define LOS_KERNEL_SIGNAL_TEST 0
#endif
#endif
#ifndef LOS_KERNEL_MISC_TEST
#define LOS_KERNEL_MISC_TEST 1
#endif
#ifndef LOS_KERNEL_TCB_VERIFY_TEST
#define LOS_KERNEL_TCB_VERIFY_TEST 1
#endif

#ifndef LOS_KERNEL_BOX_TEST
/* BOX kernel-side bookkeeping suite (sample/kernel/box): only meaningful
 * when the BOX feature is compiled in (LOSCFG_BOX) - the suite asserts the
 * kernel-context classification (OsGetCurBoxCB/g_curBoxId) that the BOX
 * dispatch maintains. Board may predefine to override. */
#if (LOSCFG_BOX == 1)
#define LOS_KERNEL_BOX_TEST 1
#else
#define LOS_KERNEL_BOX_TEST 0
#endif
#endif

#if defined(LOSCFG_ARCH_CACHE)
#define LOS_KERNEL_CACHE_TEST 1
#else
#define LOS_KERNEL_CACHE_TEST 0
#endif

#if (LOSCFG_KERNEL_TRACE == 1)
#define LOS_KERNEL_TRACE_TEST 1
#else
#define LOS_KERNEL_TRACE_TEST 0
#endif

#ifndef LOS_KERNEL_EXC_TEST
#if (defined(LOSCFG_SHELL_EXCINFO_DUMP) || (LOSCFG_BACKTRACE_TYPE != 0))
/* AArch64 exclusion lifted: the destructive fault-injection cases are
 * now gated by LOS_KERNEL_TEST_MANUAL; what remains (backtrace walks,
 * exc-hook registration/query) is non-destructive. */
#define LOS_KERNEL_EXC_TEST 1
#else
#define LOS_KERNEL_EXC_TEST 0
#endif
#endif

#if (LOSCFG_SHELL == 1)
#define LOS_KERNEL_SHELL_TEST 1
#else
#define LOS_KERNEL_SHELL_TEST 0
#endif

#ifndef LOS_KERNEL_IPC_RWSEM_TEST
#if (LOSCFG_BASE_IPC_RWSEM == 1)
#define LOS_KERNEL_IPC_RWSEM_TEST 1
#else
#define LOS_KERNEL_IPC_RWSEM_TEST 0
#endif
#endif

#ifndef LOS_FEATURE_ADAPTED
/* rk3568_m joins the ADAPTED=0 list: LOS_MDelay under IntLock hangs the
 * same way as on ws63 (master-kicked tick), and the trigger-shim
 * re-enable breaks the disable-window/ops error-code expectations. */
#if defined(LOSCFG_PLATFORM_WS63_M) || defined(LOSCFG_PLATFORM_HI3322) || \
    defined(LOSCFG_PLATFORM_RK3568_M)
#define LOS_FEATURE_ADAPTED 0
#else
#define LOS_FEATURE_ADAPTED 1
#endif
#endif

#ifndef QEMU_ADAPTED
#define QEMU_ADAPTED 0
#endif

#ifdef LOSCFG_KAL_CMSIS
#define LOS_CMSIS_TEST 1
#else
#define LOS_CMSIS_TEST 0
#endif
#if defined(LOSCFG_POSIX_API) && !defined(__aarch64__)
#define LOS_POSIX_TEST 1
#else
/* AArch64: pthread_t/mqd_t are pointer types (64-bit); the POSIX test
 * sources have int<->pointer casts that trip -Werror. Excluded until
 * they are ported - see testsuites/BUILD.gn (no posix/xts deps). */
#define LOS_POSIX_TEST 0
#endif
#if defined(LOSCFG_POSIX_API) && !defined(__aarch64__)
#define LOS_XTS_TEST 1
#else
#define LOS_XTS_TEST 0
#endif

#define LOS_CMSIS2_CORE_TASK_TEST 0
#define LOS_CMSIS2_IPC_MUX_TEST 0
#define LOS_CMSIS2_IPC_SEM_TEST 0
#define LOS_CMSIS2_IPC_EVENT_TEST 0
#define LOS_CMSIS2_IPC_MSG_TEST 0
#define LOS_CMSIS2_CORE_SWTMR_TEST 0
#define LOS_CMSIS2_HWI_TEST 0

#define LOSCFG_TEST_LLT 1
#define LOSCFG_TEST_MUCH_LOG 0

extern UINT32 volatile g_testCount;
extern UINT32 g_testTskHandle;
extern UINT32 g_testTaskID01;
extern UINT32 g_testTaskID02;
extern UINT32 g_testTaskID03;
extern UINT32 g_testTaskID04;
/* STATIC dynload cross-task cases (It_los_dynload_020/021). */
extern UINTPTR g_testDlHandle;
extern UINT32 g_hwiNum1;
extern UINT32 g_hwiNum2;
extern UINT32 g_usSemID;
extern UINT32 g_usSemID2;
extern UINT32 g_mutexTest;

extern UINT16 g_usSwTmrID;
extern UINT32 g_usSemID;
extern UINT32 g_testQueueID01;
extern UINT32 g_testQueueID02;
extern UINT32 g_testQueueID03;
extern UINT32 g_testTskHandle;
extern UINT32 g_leavingTaskNum;
extern UINT32 g_testTaskIdArray[LOSCFG_BASE_CORE_TSK_LIMIT];
extern UINT16 g_index;
extern UINT32 g_usSemID3[];
extern EVENT_CB_S g_exampleEvent;

#ifndef LOS_TASK_MIN_TEST_STACK_SIZE
#define LOS_TASK_MIN_TEST_STACK_SIZE LOSCFG_BASE_CORE_TSK_MIN_STACK_SIZE + 0x20
#endif

#ifndef TASK_TEST
#define TASK_TEST
#endif

#ifndef SWTMR_TEST
#define SWTMR_TEST
#endif

#ifndef QUEUE_TEST
#define QUEUE_TEST
#endif

#ifndef SEM_TEST
#define SEM_TEST
#endif

#ifndef EVENT_TEST
#define EVENT_TEST
#endif

#ifndef HWI_TEST
#define HWI_TEST
#endif

#ifndef TICK_TEST
#define TICK_TEST
#endif

#ifndef EXC_TEST
#define EXC_TEST
#endif

#ifndef MEMCHECK_TEST
#define MEMCHECK_TEST
#endif

#ifndef MACRO_BASE_FUNCTION_TEST
#define MACRO_BASE_FUNCTION_TEST
#endif

#ifndef MACRO_EXC_TEST
#define MACRO_EXC_TEST
#endif

#ifndef MACRO_PRESSURE_TEST
#define MACRO_PRESSURE_TEST
#endif

#ifdef MACRO_PREESSURE_TEST
#define DIVISOR 1
#else
#define DIVISOR 10
#endif

#ifndef TEST_CASE_RES_CHECK
#define TEST_CASE_RES_CHECK
#endif

#ifndef TST_IT
#define TST_IT
#endif

#define TEST_PT 1

#if (1 == OS_INCLUDE_DYNMEM)
#define TEST_BIG 1
#else
#define TEST_BIG 0
#endif

#define TASK_PRIO_TEST 25
#define TASK_PRIO_TEST_NORMAL 20

#define TEST_WAIT_TIMEOUT 100

#define TASK_LOOP_NUM 0x100000
#define QUEUE_LOOP_NUM 100
#define HWI_LOOP_NUM 10
// pressure count ,fix 1000 -> 10 for daily test
#define SWTMR_LOOP_NUM 10
// pressure count ,fix 100 -> 10 for daily test
#define SWTMR_LOOP_NUM1 10
#define TASK_NAME_NUM 10
#define TEST_TASK_RUNTIME 0x100000
#define TEST_SWTMR_RUNTIME 0x1000000
#define TEST_HWI_RUNTIME 0x100000
#define TEST_TASK_PRIORITY_LOW osPriorityBelowNormal  // tskIDLE_PRIORITY + 10
#define TEST_TASK_PRIORITY_NORMAL osPriorityNormal    // tskIDLE_PRIORITY + 11
#define TEST_TASK_PRIORITY_HIGH osPriorityAboveNormal // tskIDLE_PRIORITY + 12
#define TEST_TASK_PRIORITY_MAX osPriorityAboveNormal5

#define LOS_TASK_STATUS_DETACHED 0x0100

#define LOS_SYS_MS_PER_SECOND 1000    // Number of ms in one second.
#define LOS_SYS_US_PER_SECOND 1000000 // Number of us in one second.

#define LOS_MS_PER_TICK (LOS_SYS_MS_PER_SECOND / LOSCFG_BASE_CORE_TICK_PER_SECOND)

#ifdef __RISC_V__
#define OS_TSK_TEST_STACK_SIZE 0x2000
#elif  __XTENSA_LX6__
#define OS_TSK_TEST_STACK_SIZE 0x800
#elif defined(__aarch64__)
/* AArch64 test task: 64-bit frames are deeper and the MCS suite
 * (CAN/NET/RPC/NP/Svc) call chain overflows 0x1000. Use the same
 * 0x5000 headroom as the coverage build. */
#define OS_TSK_TEST_STACK_SIZE 0x5000
#else
#ifdef LOSCFG_TEST_KERNEL_COVERAGE
#if defined(LOSCFG_PLATFORM_STM32F407VET6) || defined(LOSCFG_PLATFORM_HT6553)
/* Small-heap board: the kernel heap is a fixed 64K slot and the gcov
 * counters leave ~27K. The SPAWNED-case child stacks (this macro) must
 * keep the same 0x1000 waterline as the non-coverage test build - the
 * upstream 0x5000 headroom leaves no contiguous block and every spawning
 * case fails at its FIRST task create (measured: 62 NO_MEMORY). The MAIN
 * test task alone needs headroom for the gcov dump call chain; it is
 * sized separately in los_TestInit. */
#define OS_TSK_TEST_STACK_SIZE 0x1000
#else
/* ARM (-O0 instrumented) test task: measured waterline exceeds 0x1000
 * (deeper -O0 frames + the gcov dump call chain at test end), so use the
 * same 0x5000 headroom the -O0 build needs. */
#define OS_TSK_TEST_STACK_SIZE 0x5000
#endif
#else
#define OS_TSK_TEST_STACK_SIZE 0x1000
#endif
#endif
/* MAIN test task (los_TestInit) stack, defined next to OS_TSK_TEST_STACK_SIZE.
 * On the stm32f407vet6 coverage build it alone carries the gcov dump call
 * chain at test end (deeper instrumented frames + the base64 streaming) and
 * needs 0x2000, while the spawned children keep the 0x1000 waterline above -
 * raising the shared macro instead starves the ~27K kernel heap and the
 * child creations fail with NO_MEMORY (measured: 62). Everywhere else the
 * main task keeps the upstream OS_TSK_TEST_STACK_SIZE. */
#if defined(LOSCFG_TEST_KERNEL_COVERAGE) && \
    (defined(LOSCFG_PLATFORM_STM32F407VET6) || defined(LOSCFG_PLATFORM_HT6553))
#define OS_TSK_MAIN_TEST_STACK_SIZE 0x2000
#else
#define OS_TSK_MAIN_TEST_STACK_SIZE OS_TSK_TEST_STACK_SIZE
#endif
#define TASK_STACK_SIZE_TEST OS_TSK_TEST_STACK_SIZE
#define TEST_TASK_STACK_SIZE OS_TSK_TEST_STACK_SIZE
#define TASK_CMSIS_STACK_SIZE_TEST 0x600

#define OS_EVENT_TIMEOUT_MAX_VAL 0xFFFFFFFF

extern UINT32 QueueUsedCountGet(VOID);
extern UINT32 TaskUsedCountGet(VOID);
#define TASK_EXISTED_NUM TaskUsedCountGet()
#define QUEUE_EXISTED_NUM QueueUsedCountGet()

#define HWI_NUM_INT_NEG (-4)
#define HWI_NUM_INT0 0
#define HWI_NUM_INT1 1
#define HWI_NUM_INT2 2
#define HWI_NUM_INT3 3
#define HWI_NUM_INT4 4
#define HWI_NUM_INT5 5
#define HWI_NUM_INT6 6
#define HWI_NUM_INT7 7
#define HWI_NUM_INT11 11
#define HWI_NUM_INT12 12
#define HWI_NUM_INT13 13
#define HWI_NUM_INT14 14
#define HWI_NUM_INT15 15
#define HWI_NUM_INT16 16
#define HWI_NUM_INT17 17
#define HWI_NUM_INT18 18
#define HWI_NUM_INT21 21
#define HWI_NUM_INT22 22
#define HWI_NUM_INT23 23
#define HWI_NUM_INT24 24
#define HWI_NUM_INT25 25
#define HWI_NUM_INT26 26
#define HWI_NUM_INT27 27
#define HWI_NUM_INT28 28
#define HWI_NUM_INT30 30
#define HWI_NUM_INT31 31
#define HWI_NUM_INT32 32
#define HWI_NUM_INT33 33
#define HWI_NUM_INT45 45
#define HWI_NUM_INT50 50
#define HWI_NUM_INT55 55
#define HWI_NUM_INT60 60
#define HWI_NUM_INT58 58
#define HWI_NUM_INT59 59

#define HWI_NUM_INT75 75
#define HWI_NUM_INT71 71
#define HWI_NUM_INT72 72
#define HWI_NUM_INT73 73

#ifdef LOSCFG_PLATFORM_WS63_M
#define TIMER_1_IRQN 27
#define HWI_NUM_TEST TIMER_1_IRQN
#define LOS_KERNEL_MULTI_HWI_TEST 0

#elif __RISC_V__
#define HWI_NUM_TEST 32
#define HWI_NUM_TEST0 33
#define HWI_NUM_TEST1 34
#define HWI_NUM_TEST2 35
#define HWI_NUM_TEST3 36
#define LOS_KERNEL_MULTI_HWI_TEST 1 // default enable multiple hwi number test case
#elif __CSKY_V2__
#define HWI_NUM_TEST 31 // csky_v2 only support one software interrupt number
#define LOS_KERNEL_MULTI_HWI_TEST 0 // csky_v2 not support multiple hwi number test case
#elif __XTENSA_LX6__
#define HWI_NUM_TEST 7 // xtensa_lx6 only support one software interrupt number
#define LOS_KERNEL_MULTI_HWI_TEST 0 // xtensa_lx6 not support multiple hwi number test case
#elif defined(LOSCFG_PLATFORM_RK3568_M)
/* AMP slave (GICv3): test SPIs must be unclaimed by the master (DT-disabled
 * serial nodes) and not collide with the slave's own handover - the safe
 * INTIDs are non-contiguous by construction, excluding the full-band sweep
 * cases (it_los_hwi_032/033, see It_los_hwi.c). */
#define HWI_NUM_TEST  153 /* GIC SPI 121 (uart5) */
#define HWI_NUM_TEST0 155 /* GIC SPI 123 (uart7); aliased with TEST1 -
                             * the two are never used in one case together */
#define HWI_NUM_TEST1 155 /* GIC SPI 123 (uart7) */
#define HWI_NUM_TEST2 157 /* GIC SPI 125 (uart9) */
#define HWI_NUM_TEST3 149 /* GIC SPI 117 (uart1) */
#define LOS_KERNEL_MULTI_HWI_TEST 1
#elif defined(__ARM_ARCH_7A__)
/* Cortex-A(GICv2):SGI(0-15)的 enable 位屏蔽、软触发 pending 清除语义在规范中
 * 是 implementation defined,很多 GICv2 实现对 SGI 不可靠(mask 拦不住 pending、
 * 读 IAR 不清 GICD_ISPENDR 位 → 重入)。PPI/SPI 的 GICD_ISENABLER/ICENABLER/
 * ISPENDR 全部标准可写可读可清,软触发(GICD_ISPENDR)可靠。故 A7 测试中断用 SPI,
 * 避开 SGI。号段选 32+(与 liteos_a 一致),避开 tick(IRQ29)等 PPI 占用。 */
#define HWI_NUM_TEST  32
#define HWI_NUM_TEST0 33
#define HWI_NUM_TEST1 34
#define HWI_NUM_TEST2 35
#define HWI_NUM_TEST3 36
#define LOS_KERNEL_MULTI_HWI_TEST 1
#else
#define HWI_NUM_TEST  HWI_NUM_INT7
#define HWI_NUM_TEST0 HWI_NUM_INT1
#define HWI_NUM_TEST1 HWI_NUM_INT11
#define HWI_NUM_TEST2 HWI_NUM_INT12
#define HWI_NUM_TEST3 HWI_NUM_INT14
#define LOS_KERNEL_MULTI_HWI_TEST 1 // default enable multiple hwi number test case
#endif

#define LOSCFG_BASE_IPC_QUEUE_CONFIG LOSCFG_BASE_IPC_QUEUE_LIMIT
#define LOSCFG_BASE_IPC_SEM_CONFIG LOSCFG_BASE_IPC_SEM_LIMIT
#define LOSCFG_BASE_CORE_SWTMR_CONFIG LOSCFG_BASE_CORE_SWTMR_LIMIT
#define LOSCFG_BASE_CORE_TSK_CONFIG LOSCFG_BASE_CORE_TSK_LIMIT
#ifndef dprintf
#define dprintf PRINTK
#endif
#define IT_SEM_COUNT_MAX LOS_SEM_COUNT_MAX

extern EVENT_CB_S g_pstEventCb01;
extern EVENT_CB_S g_pstEventCb02;
extern EVENT_CB_S g_pstEventCb03;


extern UINT32 TEST_TskDelete(UINT32 taskId);
extern UINT32 TestSemDelete(UINT32 semHandle);
extern UINT32 TestHwiDelete(UINT32 hwiNum);
extern VOID TEST_HwiDeleteAll(VOID);
extern VOID TestHwiTrigger(UINT32 hwiNum);
extern VOID TestHwiSync(VOID);
extern VOID TestHwiClear(UINT32 hwiNum);
#ifdef __RISC_V__
extern UINT64 LosCpuCycleGet(VOID);
#else
typedef struct tagHwiHandleForm {
    HWI_PROC_FUNC pfnHook;
    UINT32 uwPrioMask;
} HWI_HANDLE_FORM_S;
#endif
#define TEST_HwiCreate(ID, prio, mode, Func, irqParam) LOS_HwiCreate(ID, prio, mode, Func, irqParam)
#define uart_printf_func PRINTK

extern VOID ItSuiteLosAtomic(void);
extern VOID ItSuiteLosTask(void);
extern VOID ItSuiteLosQueue(void);
extern VOID ItSuiteLosMux(void);
extern VOID ItSuiteLosEvent(void);
extern VOID ItSuiteLosSem(void);
extern VOID ItSuiteLosRwsem(void);
extern VOID ItSuiteLosSwtmr(void);
extern VOID ItSuiteLosHwi(void);
extern VOID ItSuiteLosMem(void);
extern VOID ItSuiteLosFs(void);
extern VOID ItSuiteLosTrace(void);
extern VOID ItSuiteLosCpup(void);
extern VOID ItSuiteLosDynlink(void);
extern VOID ItSuiteLosHpl(void);
#if (LOSCFG_KERNEL_DYNLOAD == 1)
extern VOID ItSuiteLosDynload(void);
#endif
extern VOID ItSuite_Los_FatFs(void);
extern VOID ItSuiteLosLms(void);
extern VOID ItSuiteLosPm(void);
extern VOID ItSuiteLosLmk(void);
extern VOID ItSuiteLosSignal(void);
extern VOID ItSuiteLosMisc(void);
extern VOID ItSuiteLosCache(void);
extern VOID ItSuiteLosExc(void);
extern VOID ItSuiteLosShell(void);
extern VOID ItSuiteLosTcbVerify(void);
extern VOID ItSuiteLosBox(void);

#ifndef LOS_KERNEL_BOX_USR_TEST
/* BOX usr-world suite (sample/usr/box): the unified runner's usr phase,
 * executed by the boxA test entry (usr_demo/tboxA/boxA_test_main.c) via
 * the SAME shared iCunit copy (COMMON sections) as the kernel phase.
 * Requires the BOX feature AND the board's box framework link hooks
 * (usr_demo box_usr_test module + boxes_cfg entry override). */
#if (LOSCFG_BOX == 1) && defined(LOSCFG_KERNEL_TEST)
#define LOS_KERNEL_BOX_USR_TEST 1
#else
#define LOS_KERNEL_BOX_USR_TEST 0
#endif
#endif
extern VOID ItSuiteLosBoxUsr(void);

extern int PthreadFuncTestSuite(void);

extern void CmsisFuncTestSuite(void);

extern VOID ItSuite_Cmsis_Lostask(void);
extern VOID ItSuite_Cmsis_Lostask_add(void);
extern VOID ItSuite_CMSIS_Losmsg(void);
extern VOID ItSuite_CMSIS_Losmsg_add(void);
extern VOID ItSuite_CMSIS_Signal(void);
extern VOID ItSuite_CMSIS_Signal_add(void);
extern VOID ItSuite_Cmsis_LosMemBox(void);
extern VOID ItSuite_Cmsis_LosMutex(void);
extern VOID ItSuite_Cmsis_LosMutex_add(void);
extern VOID ItSuite_Cmsis_LosRobin(void);
extern VOID ItSuite_Cmsis_LosRobin_add(void);
extern VOID ItSuite_CMSIS_Losmail(void);
extern VOID ItSuite_CMSIS_Losmail_add(void);
extern VOID ItSuite_Cmsis_LosSem(void);
extern VOID ItSuite_Cmsis_LosSem_add(void);
extern VOID ItSuite_CMSIS_Swtmr(void);
extern VOID ItSuite_CMSIS_Swtmr_add(void);
extern VOID ItSuite_Cmsis_Hwi_M3(VOID);
extern VOID ItSuite_Cmsis_Hwi_M3_add(void);
extern VOID ItSuite_CMSIS_Wait(void);
extern VOID ItSuite_CMSIS_Wait_add(VOID);

#define OS_MS_TO_TICK(ms) (((ms) * (UINT64)LOSCFG_BASE_CORE_TICK_PER_SECOND) / 1000)

extern UINT32 g_usSemID;
extern UINT32 g_auwTestTaskID[LOSCFG_BASE_CORE_TSK_LIMIT];

extern LosQueueCB *g_pstAllQueue;
extern UINT32 g_taskMaxNum;

extern LITE_OS_SEC_BSS_INIT LOS_DL_LIST g_stUnusedSemList;

extern VOID LOS_Schedule(VOID);
extern LosTaskCB *g_osTaskCBArray;

extern VOID OsCpupStart(VOID);
extern VOID OsCpupStop(VOID);

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

/* fuzz suite (KERNEL_FUZZ build): single entry aggregating every module
 * suite -- see sample/fuzz/it_fuzz.c */
#ifdef LOSCFG_KERNEL_FUZZ
extern VOID ItSuiteFuzzAll(VOID);
#endif

#endif /* _OSTEST_H */
