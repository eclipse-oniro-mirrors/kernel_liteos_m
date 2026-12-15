/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2022 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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
#include "los_queue_pri.h"
#ifdef LOSCFG_BASE_CORE_CPUP
#include "los_cpup.h"
#endif
#include "los_tick.h"
#include "los_swtmr_pri.h"
#include "los_mux.h"
#include "securec.h"
#include "securectype.h"
#include "test_common.h"
#ifdef LOSCFG_KERNEL_SMP
#include "los_atomic.h" /* SMP task cases use LOS_AtomicInc (liteos_a chain) */
#endif /* LOSCFG_KERNEL_SMP */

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
#define LOS_KERNEL_CORE_TASK_TEST 1
#ifdef LOSCFG_BASE_IPC_MUX
#define LOS_KERNEL_IPC_MUX_TEST 1
#else
#define LOS_KERNEL_IPC_MUX_TEST 0
#endif
#ifdef LOSCFG_BASE_IPC_SEM
#define LOS_KERNEL_IPC_SEM_TEST 1
#else
#define LOS_KERNEL_IPC_SEM_TEST 0
#endif
#ifdef LOSCFG_BASE_IPC_EVENT
#define LOS_KERNEL_IPC_EVENT_TEST 1
#else
#define LOS_KERNEL_IPC_EVENT_TEST 0
#endif
#ifdef LOSCFG_BASE_IPC_QUEUE
#define LOS_KERNEL_IPC_QUEUE_TEST 1
#else
#define LOS_KERNEL_IPC_QUEUE_TEST 0
#endif
#ifdef LOSCFG_BASE_CORE_SWTMR
#define LOS_KERNEL_CORE_SWTMR_TEST 1
#else
#define LOS_KERNEL_CORE_SWTMR_TEST 0
#endif
#ifndef LOS_KERNEL_HWI_TEST
#define LOS_KERNEL_HWI_TEST 1
#endif
#define LOS_KERNEL_FS_TEST 0
#define LOS_KERNEL_MEM_TEST 1
#if defined(LOSCFG_BASE_CORE_CPUP) && !defined(LOSCFG_OBSOLETE_API)
#define LOS_KERNEL_CORE_CPUP_TEST 1
#else
#define LOS_KERNEL_CORE_CPUP_TEST 0
#endif
#if defined(LOSCFG_BASE_CORE_CPUP) && defined(LOSCFG_OBSOLETE_API)
#define LOS_KERNEL_CORE_CPUP_OBSOLETE_TEST 1
#else
#define LOS_KERNEL_CORE_CPUP_OBSOLETE_TEST 0
#endif
#define LOS_KERNEL_DYNLINK_TEST 0
/* DSO test images are generated at build time; suite runs on AARCH32/RISC-V only. */
#if defined(LOSCFG_KERNEL_DYNLOAD) && (defined(LOSCFG_ARCH_ARM_AARCH32) || defined(LOSCFG_ARCH_RISCV))
#define LOS_KERNEL_DYNLOAD_TEST 1
#else
#define LOS_KERNEL_DYNLOAD_TEST 0
#endif
#define LOS_KERNEL_TICKLESS_TEST 0
#ifdef LOSCFG_KERNEL_PM
#define LOS_KERNEL_PM_TEST 1
#else
#define LOS_KERNEL_PM_TEST 0
#endif
#ifdef LOSCFG_KERNEL_HPL
#define LOS_KERNEL_HPL_TEST 1
#else
#define LOS_KERNEL_HPL_TEST 0
#endif
#ifdef LOSCFG_KERNEL_CPPSUPPORT
#define LOS_KERNEL_CPPSUPPORT_TEST 1
#else
#define LOS_KERNEL_CPPSUPPORT_TEST 0
#endif
#ifdef LOSCFG_KERNEL_LMS
#define LOS_KERNEL_LMS_TEST 1
#else
#define LOS_KERNEL_LMS_TEST 0
#endif
#define LOS_KERNEL_LMK_TEST 0
#ifndef LOS_KERNEL_SIGNAL_TEST
#if defined(LOSCFG_ARCH_ARM_CORTEX_M) && defined(LOSCFG_KERNEL_SIGNAL)
#define LOS_KERNEL_SIGNAL_TEST 1
#else
#define LOS_KERNEL_SIGNAL_TEST 0
#endif
#endif
#define LOS_KERNEL_MISC_TEST 1
#define LOS_KERNEL_TCB_VERIFY_TEST 1

#if defined(LOSCFG_ARCH_CACHE)
#define LOS_KERNEL_CACHE_TEST 1
#else
#define LOS_KERNEL_CACHE_TEST 0
#endif

#ifdef LOSCFG_KERNEL_TRACE
#define LOS_KERNEL_TRACE_TEST 1
#else
#define LOS_KERNEL_TRACE_TEST 0
#endif

#ifdef LOSCFG_KERNEL_PERF
#define LOS_KERNEL_PERF_TEST 1
#else
#define LOS_KERNEL_PERF_TEST 0
#endif

#if (defined(LOSCFG_SHELL_EXCINFO_DUMP) || (LOSCFG_BACKTRACE_TYPE != 0))
/* AArch64 exclusion lifted: the destructive fault-injection cases are
 * now gated by LOS_KERNEL_TEST_MANUAL; what remains (backtrace walks,
 * exc-hook registration/query) is non-destructive. */
#define LOS_KERNEL_EXC_TEST 1
#else
#define LOS_KERNEL_EXC_TEST 0
#endif

#ifdef LOSCFG_SHELL
#define LOS_KERNEL_SHELL_TEST 1
#else
#define LOS_KERNEL_SHELL_TEST 0
#endif

#ifdef LOSCFG_SUPPORT_FATFS
#define LOS_KERNEL_FATFS_TEST 1
#else
#define LOS_KERNEL_FATFS_TEST 0
#endif

#ifdef LOSCFG_BASE_IPC_RWSEM
#define LOS_KERNEL_IPC_RWSEM_TEST 1
#else
#define LOS_KERNEL_IPC_RWSEM_TEST 0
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
#ifdef LOSCFG_KERNEL_SMP
extern UINT32 g_testCount2;
#endif /* LOSCFG_KERNEL_SMP */
extern UINT32 g_testTskHandle;
extern UINT32 g_testTaskID01;
extern UINT32 g_testTaskID02;
extern UINT32 g_testTaskID03;
extern UINT32 g_testTaskID04;
extern UINT32 g_hwiNum1;
extern UINT32 g_hwiNum2;
extern UINT32 g_usSemID;
extern UINT32 g_usSemID2;
#ifdef LOSCFG_KERNEL_SMP

/*
 * SMP test helper family (liteos_a testsuites osTest.h:147-152 +
 * osTest.c:143-312): tick wrappers, non-yielding busy delay, seeded random.
 * Used by the ported TEST_FULL-tier SMP task cases; case bodies are
 * SMP-gated so on UP builds these are dead code (gc-stripped).
 */
#define TestTickCountGet LOS_TickCountGet
extern UINT32 TRandom(VOID);
#endif /* LOSCFG_KERNEL_SMP */
extern UINT32 g_mutexTest;

extern UINT32 g_usSwTmrID;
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
#ifdef LOSCFG_KERNEL_SMP
#define LOS_TASK_MIN_TEST_STACK_SIZE OS_TSK_TEST_STACK_SIZE
#else
#define LOS_TASK_MIN_TEST_STACK_SIZE LOSCFG_BASE_CORE_TSK_MIN_STACK_SIZE + 0x20
#endif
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
#ifdef LOSCFG_KERNEL_SMP
/* liteos_a testsuites osTest.h:112 - priority of suite-created subtasks
 * (SMP cases); same value as TASK_PRIO_TEST here. */
#define TASK_PRIO_TEST_TASK 25
#define TASK_PRIO_TEST_SWTMR 4
#endif /* LOSCFG_KERNEL_SMP */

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

#ifdef LOSCFG_KERNEL_SMP
#define OS_TASK_STATUS_DETACHED 0
#define OS_TASK_STATUS_CHECK_MASK  0x05FFU
#define TEST_TIMESLICE_TICKS  (LOSCFG_BASE_CORE_TIMESLICE_TIMEOUT / (1000000 / LOSCFG_BASE_CORE_TICK_PER_SECOND))

/* Poll a task's masked status until `wantMask` appears (bounded, ticks).
 */
#define TEST_POLL_TASK_STATUS(tid, wantMask, retVar, budgetTicks)                     \
    do {                                                                              \
        UINT32 poll__ = (budgetTicks);                                                \
        (retVar) = OS_TCB_FROM_TID(tid)->taskStatus & OS_TASK_STATUS_CHECK_MASK;      \
        while (((retVar) & (wantMask)) == 0 && (poll__ != 0)) {                       \
            LOS_TaskDelay(1);       \
            (retVar) = OS_TCB_FROM_TID(tid)->taskStatus & OS_TASK_STATUS_CHECK_MASK;  \
            poll__--;                                                                 \
        }                                                                             \
    } while (0)
#define TEST_YIELD_WAIT_COUNT(budgetTicks, flag)                                      \
    do {                                                                              \
        UINT32 wait__ = (budgetTicks);                                                \
        while ((g_testCount != (flag)) && (wait__ != 0)) {                            \
            LOS_TaskDelay(1);                                                         \
            wait__--;                                                                 \
        }                                                                             \
    } while (0)
#endif /* LOSCFG_KERNEL_SMP */

#define LOS_SYS_MS_PER_SECOND 1000    // Number of ms in one second.
#define LOS_SYS_US_PER_SECOND 1000000 // Number of us in one second.

#define LOS_MS_PER_TICK (LOS_SYS_MS_PER_SECOND / LOSCFG_BASE_CORE_TICK_PER_SECOND)

#ifdef __RISC_V__
#ifdef LOSCFG_SUPPORT_LONG_DOUBLE
/*
 * Enabling 113-bit long double on RISC-V requires supporting 113-bit binary
 * significand precision, which greatly increases the stack usage of floating-point
 * formatting and exceeds the 0x2000 stack space.
 */
#define OS_TSK_TEST_STACK_SIZE 0x4000
#else
#define OS_TSK_TEST_STACK_SIZE 0x2000
#endif
#elif  __XTENSA_LX6__
#define OS_TSK_TEST_STACK_SIZE 0x800
#elif defined(__aarch64__)
/* AArch64 test task: 64-bit frames are deeper and the MCS suite
 * (CAN/NET/RPC/NP/Svc) call chain overflows 0x1000. Use the same
 * 0x5000 headroom as the coverage build. */
#define OS_TSK_TEST_STACK_SIZE 0x5000
#else
#ifdef LOSCFG_TEST_KERNEL_COVERAGE
/* ARM (-O0 instrumented) test task: measured waterline exceeds 0x1000
 * (deeper -O0 frames + the gcov dump call chain at test end), so use the
 * same 0x5000 headroom the -O0 build needs. */
#define OS_TSK_TEST_STACK_SIZE 0x5000
#else
#define OS_TSK_TEST_STACK_SIZE 0x1000
#endif
#endif
#define TASK_STACK_SIZE_TEST OS_TSK_TEST_STACK_SIZE
#define TEST_TASK_STACK_SIZE OS_TSK_TEST_STACK_SIZE
#define TASK_CMSIS_STACK_SIZE_TEST 0x600

#ifdef LOSCFG_KERNEL_SMP
/*
 * Task-param init helpers (liteos_a testsuites osTest.h:89-103).
 * Both macros expand to exactly one statement; call sites provide the
 * terminating ';'. The AFFI helper runs INIT inside its own do-while and
 * appends the affinity assignment within the same statement.
 */
#define TEST_TASK_PARAM_INIT(testTask, task_name, entry, prio)                              \
    do {                                                                                    \
        (void)memset_s(&(testTask), sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S)); \
        (testTask).pfnTaskEntry = (TSK_ENTRY_FUNC)entry;                                    \
        (testTask).uwStackSize = TASK_STACK_SIZE_TEST;                                      \
        (testTask).pcName = task_name;                                                      \
        (testTask).usTaskPrio = prio;                                                       \
        (testTask).uwResved = LOS_TASK_STATUS_DETACHED;                                     \
    } while (0)

#define TEST_TASK_PARAM_INIT_AFFI(testTask, task_name, entry, prio, affi) \
    do {                                                                 \
        TEST_TASK_PARAM_INIT(testTask, task_name, entry, prio);          \
        (testTask).usCpuAffiMask = affi;                                 \
    } while (0)
#endif /* LOSCFG_KERNEL_SMP */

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

/* [软触发通道能力声明] 与 src/osTest.c TestHwiTrigger 派发链同口径镜像:
 * RISC-V 且非 WS63(TIMER1 硬件通道)非 CLIC(hi3322 软触发)时, TestHwiTrigger 落到
 * no-op 兜底桩(仅 HalIrqEnable, 无真中断注入; LOS_HwiTrigger 对应 triggerIrq op
 * 亦为空), 依赖中断注入的用例(如 trace 039~066 注入链族)在该类板上不可执行,
 * 注册点按本宏隔离——qemu_riscv(riscv_virt PLIC 无软触发)即此类板。 */
#if defined(__RISC_V__) && !defined(LOSCFG_PLATFORM_WS63_M) && !defined(LOSCFG_RISCV_LCMP_CLIC)
#define TEST_HWI_TRIG_NO_SOFTTRIG 1
#endif
#ifdef LOSCFG_KERNEL_SMP
extern VOID TestDumpCpuid(VOID);
extern UINT32 g_testPeriod;
#ifndef LOOP
#define LOOP 10 /* liteos_a It_smp_hwi.h:44 / It_los_event.h:46 */
#endif
#endif /* LOSCFG_KERNEL_SMP */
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
#ifdef LOSCFG_KERNEL_SMP
extern VOID ItSuiteSmpTask(void);
extern VOID ItSuiteSmpSem(void);
extern VOID ItSuiteSmpMux(void);
extern VOID ItSuiteSmpEvent(void);
extern VOID ItSuiteSmpQueue(void);
extern VOID ItSuiteSmpSwtmr(void);
extern VOID ItSuiteSmpHwi(void);
extern VOID ItSuiteSmpCpup(void);
#endif /* LOSCFG_KERNEL_SMP */

extern VOID ItSuiteLosHwi(void);
extern VOID ItSuiteLosMem(void);
extern VOID ItSuiteLosTrace(void);
extern VOID ItSuiteLosPerf(void);
extern VOID ItSuiteLosCpup(void);
extern VOID ItSuiteLosCpupObsolete(void);
extern VOID ItSuiteLosDynlink(void);
extern VOID ItSuiteLosHpl(void);
extern VOID ItSuiteLosCppsupport(void);
#ifdef LOSCFG_KERNEL_DYNLOAD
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
extern VOID ItSuiteFatfs(void);
extern VOID ItSuiteLosTcbVerify(void);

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

extern LosQueueCB *g_osAllQueue;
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

/* dtfuzz suite (KERNEL_DTFUZZ build): coverage-guided engine entry --
 * see sample/dtfuzz/it_dtfuzz.c */
#ifdef LOSCFG_KERNEL_DTFUZZ
extern VOID ItSuiteDtfuzzAll(VOID);
#endif

#ifdef LOSCFG_TEST_KERNEL_FLASH_STAT
extern VOID LosFlashLinkRef(VOID);
#endif

#endif /* _OSTEST_H */
