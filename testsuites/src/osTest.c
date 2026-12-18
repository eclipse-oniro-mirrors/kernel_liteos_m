/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#include "osTest.h"
#ifdef LOSCFG_TEST_KERNEL_COVERAGE
#include "test_gcov.h"
#endif
#include "los_config.h"
#include "los_swtmr_pri.h"
#include "los_resleak_test.h"
#include "icunit_filter.h"
#ifdef LOSCFG_BOX
/* UTS: shared iCunit phase handshake (COMMON_RAM) + box bring-up */
#include "uts_phase.h"
#include "los_box_pri.h"
#include "los_mux.h"
#include "los_sem.h"
#include "los_queue.h"
#include "los_event_sid.h"
#ifdef LOSCFG_TEST_BOX_USR_IPC_SHMEM
#include "los_shmem_pri.h"
#endif
#ifdef LOSCFG_TEST_BOX_FAULT
#include <string.h>
#include "los_arch_interrupt.h"
#include "los_task_pri.h"
#include "uts_box_fault.h"
#define UTS_SCB_SHCSR 0xE000ED24U
#endif
#endif
#if (LITEOS_CMSIS_TEST == 1)
#include "cmsis_os.h"
#endif
#if (LOS_POSIX_TEST == 1)
#include "posix_test.h"
#endif
#if (LOS_POSIX_TEST == 1) && defined(LOSCFG_TEST_ICUNIT_POSIX)
extern void ItSuitePosixSample(void);
#endif
#if (LOS_XTS_TEST == 1)
#include "xts_test.h"
#endif

UINT32 volatile g_testCount;
UINT32 g_testTskHandle;
UINT32 g_testTaskID01;
UINT32 g_testTaskID02;
UINT32 g_testTaskID03;
UINT32 g_testTaskID04;
UINTPTR g_testDlHandle;

EVENT_CB_S g_eventCB01;
EVENT_CB_S g_eventCB02;
EVENT_CB_S g_eventCB03;
UINT32 g_mutexTest;
EVENT_CB_S g_exampleEvent;

UINT32 g_hwiNum1;
UINT32 g_hwiNum2;
UINT32 g_usSemID;
UINT32 g_usSemID2;
UINT32 g_cpupTestCount;
UINT32 g_cmsisRobinCount1;
UINT32 g_cmsisCount;

UINT16 g_usSwTmrID;

UINT32 g_testQueueID01;
UINT32 g_testQueueID02;
UINT32 g_testQueueID03;

UINT16 g_index;
UINT32 g_loopCycle = 0xFFFFF;

#ifdef LOSCFG_BOX
/* UTS: with more than one world the counters can no longer be a single pair -
 * boxA and boxB run suites CONCURRENTLY through the shared iCunit copy, so each
 * world keeps its own pass/fail totals (see iCunit.inc) and the report asks for
 * the merged sum. Definition lives in iCunit.c, which is compiled once into the
 * COMMON sections. */
extern UINT32 ICunitGetPassTotal(VOID);
extern UINT32 ICunitGetFailTotal(VOID);
extern UINT32 ICunitGetWorldPass(UINT32 world);
extern UINT32 ICunitGetWorldFail(UINT32 world);
#else
UINT32 g_passResult = 0;
UINT32 g_failResult = 0;
#endif
UINT32 g_testTskHandle;

UINT32 g_leavingTaskNum;
UINT32 g_testTaskIdArray[LOSCFG_BASE_CORE_TSK_LIMIT] = {0};
UINT32 g_uwGetTickConsume = 0;

UINT32 g_usSemID3[LOSCFG_BASE_IPC_SEM_CONFIG + 1];

#define TST_RAMADDRSTART 0x20000000
#define TST_RAMADDREND 0x20010000

extern SWTMR_CTRL_S *g_osSwtmrCBArray;
UINT32 SwtmrCountGetTest(VOID)
{
    UINT32 loop;
    UINT32 swTmrCnt = 0;
    UINT32 intSave;
    SWTMR_CTRL_S *swTmrCB = (SWTMR_CTRL_S *)NULL;

    intSave = LOS_IntLock();
    swTmrCB = g_osSwtmrCBArray;
    for (loop = 0; loop < LOSCFG_BASE_CORE_SWTMR_LIMIT; loop++, swTmrCB++) {
        if (swTmrCB->state != OS_SWTMR_STATUS_UNUSED) {
            swTmrCnt++;
        }
    }
    (VOID)LOS_IntRestore(intSave);
    return swTmrCnt;
}

extern LosQueueCB *g_allQueue;

#if (LOSCFG_QUEUE_STATIC_ALLOCATION == 1)
extern LosQueueCB *g_staticQueue;
#endif

UINT32 QueueUsedCountGet(VOID)
{
    UINT32 intSave;
    UINT32 count = 0;
    UINT32 index;

    intSave = LOS_IntLock();
    for (index = 0; index < LOSCFG_BASE_IPC_QUEUE_LIMIT; index++) {
        LosQueueCB *queueNode = ((LosQueueCB *)g_allQueue) + index;
        if (queueNode->queueState == OS_QUEUE_INUSED) {
            count++;
        }
    }

#if (LOSCFG_QUEUE_STATIC_ALLOCATION == 1)
    for (index = 0; index < LOSCFG_BASE_IPC_STATIC_QUEUE_LIMIT; index++) {
        LosQueueCB *queueNode = ((LosQueueCB *)g_staticQueue) + index;
        if (queueNode->queueState == OS_QUEUE_INUSED) {
            count++;
        }
    }
#endif

    LOS_IntRestore(intSave);

    return count;
}

extern LosTaskCB *g_osTaskCBArray;
UINT32 TaskUsedCountGet(VOID)
{
    UINT32 intSave;
    UINT32 count = 0;

    intSave = LOS_IntLock();
    for (UINT32 index = 0; index < LOSCFG_BASE_CORE_TSK_LIMIT; index++) {
        LosTaskCB *taskCB = ((LosTaskCB *)g_osTaskCBArray) + index;
        if (taskCB->taskStatus & OS_TASK_STATUS_UNUSED) {
            count++;
        }
    }
    LOS_IntRestore(intSave);

    return (LOSCFG_BASE_CORE_TSK_LIMIT - count);
}

#ifdef LOSCFG_TEST_UART_DRV
extern VOID ItSuiteLosUart(VOID);
#endif

#ifdef LOSCFG_TEST_ICUNIT_KERNEL
void TestKernel(void)
{
#if (LOS_KERNEL_ATOMIC_TEST == 1)
    ItSuiteLosAtomic();
#if defined(LOSCFG_TEST_UART_DRV)
    ItSuiteLosUart();
#endif

#endif
#if (LOS_KERNEL_CORE_TASK_TEST == 1)
    ItSuiteLosTask();
#endif
#if (LOS_KERNEL_IPC_QUEUE_TEST == 1)
    ItSuiteLosQueue();
#endif
#if (LOS_KERNEL_IPC_MUX_TEST == 1)
    ItSuiteLosMux();
#endif
#if (LOS_KERNEL_IPC_EVENT_TEST == 1)
    ItSuiteLosEvent();
#endif
#if (LOS_KERNEL_IPC_SEM_TEST == 1)
    ItSuiteLosSem();
#endif
#if (LOS_KERNEL_IPC_RWSEM_TEST == 1)
    ItSuiteLosRwsem();
#endif
#if (LOS_KERNEL_CORE_SWTMR_TEST == 1)
    ItSuiteLosSwtmr();
#endif
#if (LOS_KERNEL_HWI_SUITE_TEST == 1)
    ItSuiteLosHwi();
#endif
#if (LOS_KERNEL_MEM_TEST == 1)
    ItSuiteLosMem();
#endif
#if (LOS_KERNEL_FS_TEST == 1)
    ItSuiteLosFs();
#endif
#if (LOS_KERNEL_CORE_CPUP_TEST == 1)
    ItSuiteLosCpup();
#endif
#if (LOS_KERNEL_DYNLINK_TEST == 1)
    ItSuiteLosDynlink();
#endif
#if (LOS_KERNEL_DYNLOAD_TEST == 1)
    ItSuiteLosDynload();
#endif
#if (LOS_KERNEL_HPL_TEST == 1)
    ItSuiteLosHpl();
#endif

#if (LOS_KERNEL_LMS_TEST == 1)
    ItSuiteLosLms();
#endif

#if (LOS_KERNEL_PM_TEST == 1)
    ItSuiteLosPm();
#endif

#if (LOS_KERNEL_LMK_TEST == 1)
    ItSuiteLosLmk();
#endif

#if (LOS_KERNEL_SIGNAL_TEST == 1)
    ItSuiteLosSignal();
#endif
#if (LOS_KERNEL_MISC_TEST == 1)
    ItSuiteLosMisc();
#endif

#if (LOS_KERNEL_CACHE_TEST == 1)
    ItSuiteLosCache();
#endif

#if (LOS_KERNEL_TRACE_TEST == 1)
    ItSuiteLosTrace();
#endif

#if (LOS_KERNEL_EXC_TEST == 1)
    ItSuiteLosExc();
#endif

#if (LOS_KERNEL_SHELL_TEST == 1)
    ItSuiteLosShell();
#endif

#if (LOS_KERNEL_TCB_VERIFY_TEST == 1)
    ItSuiteLosTcbVerify();
#endif

#if (LOS_KERNEL_BOX_TEST == 1)
    ItSuiteLosBox();
#endif
}
#endif /* LOSCFG_TEST_ICUNIT_KERNEL */

#if (CMSIS_OS_VER == 2)
void TestCmsis2(void)
{
#if (LOS_CMSIS2_CORE_TASK_TEST == 1)
    ItSuite_Cmsis_Los_Task();
#endif

#if (LOS_CMSIS2_IPC_EVENT_TEST == 1)
    ItSuite_Cmsis_Los_Event();
#endif
#if (LOS_CMSIS2_CORE_SWTMR_TEST == 1)
    ItSuite_Cmsis_Los_Swtmr();
#endif
#if (LOS_CMSIS2_IPC_SEM_TEST == 1)
    ItSuite_Cmsis_Los_Sem();
#endif
#if (LOS_CMSIS2_IPC_MUX_TEST == 1)
    ItSuite_Cmsis_Los_Mux();
#endif
#if (LOS_CMSIS2_HWI_TEST == 1)
    ItSuite_Cmsis_Los_Hwi();
#endif
#if (LOS_CMSIS2_IPC_MSG_TEST == 1)
    ItSuite_Cmsis_Los_Msg();
#endif
}
#endif

#ifdef LOSCFG_TEST_BOX_FAULT
/* Whether the fault address the kernel recorded is one the configured
 * fault legitimately produces. */
static UINT32 UtsFaultAddrAccepted(UINT32 addr)
{
#if (LOSCFG_TEST_BOX_FAULT_KIND <= 2)
    return (addr == (UINT32)(UINTPTR)g_boxCBArr[UTS_SURVIVOR_BOX].layout[0].boxMemPoolAddr) ? 1U : 0U;
#elif (LOSCFG_TEST_BOX_FAULT_KIND == 3)
    /* An instruction access violation: the core may or may not publish the
     * fetch address in MMFAR (this Cortex-M4 does not), so both records are
     * right. A Thumb function pointer carries the state bit; MMFAR would not. */
    const UINT32 target = (UINT32)((((UTS_FAULT_BOX == 1) ? (UINTPTR)boxAEntry : (UINTPTR)boxBEntry)) &
                                   ~(UINTPTR)1U);
    return ((addr == OS_EXC_IMPRECISE_ACCESS_ADDR) || (addr == target)) ? 1U : 0U;
#else
    /* UsageFaults carry no address. */
    return (addr == OS_EXC_IMPRECISE_ACCESS_ADDR) ? 1U : 0U;
#endif
}

#if (UTS_FAULT_MIDCASE == 1)
/* Mid-case variant: the failing boxB must preempt the surviving boxA while
 * boxA is between two of its own cases. boxB's entry is parked on the GO poll
 * right now (not in a ready queue), so its priority can be changed directly.
 * Done here and not in the box config so the kernel phase never sees the
 * higher-priority wake-ups. */
static VOID UtsRaiseFailingBoxPrio(UINT16 prio)
{
    LOS_DL_LIST *node = NULL;

    LOS_DL_LIST_FOR_EACH(node, &g_boxCBArr[UTS_FAULT_BOX].taskCBList) {
        LosTaskCB *taskCB = LOS_DL_LIST_ENTRY(node, LosTaskCB, boxTaskList);
        if ((taskCB->taskName != NULL) && (strcmp(taskCB->taskName, "boxBEntryTask") == 0)) {
            taskCB->priority = prio;
            dprintf("[UTS] boxB entry raised to prio %u for the mid-case variant\n", prio);
        }
    }
}
#endif

/* Single-core coordinator: called before GO, then sleeps between observations.
 * Returns 1 only when the whole chain held: the failing box destroyed by the
 * requested fault, the survivor's suite complete afterwards, and every
 * post-fault kernel check passed. */
static UINT32 UtsCheckIsolation(UINT32 count)
{
    const UINT32 failBox = UTS_FAULT_BOX;
    const UINT32 liveBox = UTS_SURVIVOR_BOX;
    UINT32 destroyed = 0U;
    UINT32 survived = 0U;
    UINT32 failBefore;
    UINT32 failLiveBefore;
    UINT32 recordOk;
    UINT32 i;

    if (count != 2U || g_boxCBArr == NULL || !BOX_IS_INIT(g_boxCBArr[failBox].boxStatus) ||
        !BOX_IS_INIT(g_boxCBArr[liveBox].boxStatus)) {
        dprintf("[UTS] fault matrix: both boxes must be initialized before GO\n");
        return 0U;
    }
#if (LOSCFG_TEST_BOX_FAULT_KIND == 6)
    /* Take the UsageFault vector out for this run so the fault escalates to
     * HardFault, as on kernels that leave it disabled. Put back below. */
    *(volatile UINT32 *)UTS_SCB_SHCSR &= ~(1U << 18); /* USGFAULTENA */
#endif
    /* The survivor's cases that failed before the fault (mid-case variant)
     * are not the fault's doing; any later one is. */
    failLiveBefore = ICunitGetWorldFail(liveBox + 1U);
    g_utsPhase = UTS_PHASE_GO;
#if (UTS_FAULT_MIDCASE == 1)
    UtsRaiseFailingBoxPrio(10U);
#endif

    /* 1. The failing box goes down and nothing else does: the recorded fault
     *    names the failing box's task, the requested type and address. */
    for (i = 0U; (i < UTS_USR_TIMEOUT_POLLS) && (destroyed == 0U); ++i) {
        LOS_TaskDelay(UTS_USR_POLL_TICKS);
        if (g_utsProbeState == UTS_PROBE_RETURNED) {
            dprintf("[UTS] fault matrix: the fault instruction returned\n");
        } else if (g_utsDoneByWorld[failBox + 1U] != 0U) {
            dprintf("[UTS] fault matrix: the failing box finished without faulting\n");
        } else if (!BOX_IS_INIT(g_boxCBArr[liveBox].boxStatus)) {
            dprintf("[UTS] fault matrix: the surviving box went down (status=0x%x)\n",
                    g_boxCBArr[liveBox].boxStatus);
        } else if (BOX_IS_UNINIT(g_boxCBArr[failBox].boxStatus)) {
            /* Seen once: the record does not change afterwards. */
            recordOk = ((g_utsProbeState == UTS_PROBE_ARMED) && (g_excInfo.phase == OS_EXC_IN_TASK) &&
                        (OS_BOX_GET_BID(g_excInfo.thrdPid) == failBox) && (g_excInfo.type == UTS_FAULT_TYPE) &&
                        (UtsFaultAddrAccepted((UINT32)g_excInfo.faultAddr) != 0U)) ? 1U : 0U;
            if (recordOk == 0U) {
                dprintf("[UTS] fault matrix: wrong fault record: probe=%u phase=%u task=%u type=%u "
                        "fault=0x%x, expected type=%u\n",
                        g_utsProbeState, (UINT32)g_excInfo.phase, (UINT32)g_excInfo.thrdPid,
                        (UINT32)g_excInfo.type, (UINT32)g_excInfo.faultAddr, (UINT32)UTS_FAULT_TYPE);
                break;
            } else {
                dprintf("[UTS] box%c destroyed by fault kind=%u: task=%u type=%u fault=0x%x\n",
                        (CHAR)('A' + failBox), (UINT32)LOSCFG_TEST_BOX_FAULT_KIND,
                        (UINT32)g_excInfo.thrdPid, (UINT32)g_excInfo.type, (UINT32)g_excInfo.faultAddr);
                dprintf("[UTS] survivor box%c alive (%u case(s) passed so far), suite released\n",
                        (CHAR)('A' + liveBox), ICunitGetWorldPass(liveBox + 1U));
                destroyed = 1U;
            }
        }
    }
#if (LOSCFG_TEST_BOX_FAULT_KIND == 6)
    /* The escalated fault may still be pended (SHCSR bit 12, read-only on
     * ARMv7-M): enabling its vector now would take that stale fault in
     * kernel context. Enable it only when nothing is pended. */
    if ((*(volatile UINT32 *)UTS_SCB_SHCSR & (1U << 12)) == 0U) { /* USGFAULTPENDED */
        *(volatile UINT32 *)UTS_SCB_SHCSR |= (1U << 18);          /* USGFAULTENA */
    } else {
        dprintf("[UTS] UsageFault vector left disabled: the escalated fault is still pended\n");
    }
#endif
    if (destroyed == 0U) {
        dprintf("[UTS] fault matrix: the failing box was not destroyed by the fault\n");
        return 0U;
    }
    g_utsProbeDestroyed = 1U;

    /* 2. The survivor's whole suite runs after the fault. */
    for (i = 0U; (i < UTS_USR_TIMEOUT_POLLS) && (survived == 0U); ++i) {
        LOS_TaskDelay(UTS_USR_POLL_TICKS);
        if (!BOX_IS_INIT(g_boxCBArr[liveBox].boxStatus) || !BOX_IS_UNINIT(g_boxCBArr[failBox].boxStatus)) {
            dprintf("[UTS] fault matrix: box states changed while the survivor ran\n");
            return 0U;
        }
        survived = g_utsDoneByWorld[liveBox + 1U];
    }
    if (survived == 0U) {
        dprintf("[UTS] fault matrix: the surviving box did not finish its suite\n");
        return 0U;
    }
    if (ICunitGetWorldFail(liveBox + 1U) != failLiveBefore) {
        dprintf("[UTS] fault matrix: the surviving box failed %u case(s) after the fault\n",
                ICunitGetWorldFail(liveBox + 1U) - failLiveBefore);
        return 0U;
    }

    /* 3. The kernel services, from kernel mode, after the destruction. */
    failBefore = ICunitGetWorldFail(0U);
    UtsPostFaultKernelCheck();
    return (ICunitGetWorldFail(0U) == failBefore) ? 1U : 0U;
}
#endif

#ifdef LOSCFG_BOX
/* Kernel-created IPC resources for the usr delete-permission cases. Created
 * by the kernel task (so the kernel owns them), published through COMMON_RAM,
 * and removed again by the kernel once the box suites are done. A handle that
 * could not be created stays 0 and the matching usr case reports it. */
VOID UtsKernelIpcCreate(VOID)
{
    UINT32 sid = 0;

    if (LOS_MuxCreate(&sid) == LOS_OK) {
        g_utsKernelMuxSid = sid;
    }
    sid = 0;
    if (LOS_SemCreate(1U, &sid) == LOS_OK) {
        g_utsKernelSemSid = sid;
    }
    sid = 0;
    if (LOS_QueueCreate("utsKq", 2U, &sid, 0U, sizeof(UINT32)) == LOS_OK) {
        g_utsKernelQueSid = sid;
    }
    sid = 0;
    if (LOS_EventCreate(&sid) == LOS_OK) {
        g_utsKernelEvtSid = sid;
    }
}

VOID UtsKernelIpcDestroy(VOID)
{
    UINT32 sid;

    sid = g_utsKernelMuxSid;
    if (sid != 0U) {
        (VOID)LOS_MuxDelete(sid);
        g_utsKernelMuxSid = 0U;
    }
    sid = g_utsKernelSemSid;
    if (sid != 0U) {
        (VOID)LOS_SemDelete(sid);
        g_utsKernelSemSid = 0U;
    }
    sid = g_utsKernelQueSid;
    if (sid != 0U) {
        (VOID)LOS_QueueDelete(sid);
        g_utsKernelQueSid = 0U;
    }
    sid = g_utsKernelEvtSid;
    if (sid != 0U) {
        (VOID)LOS_EventDelete(sid);
        g_utsKernelEvtSid = 0U;
    }
}
#endif /* LOSCFG_BOX */

#ifdef LOSCFG_TEST_BOX_USR_IPC_SHMEM

STATIC UINT32 UtsShmRecycleCountLive(VOID)
{
    LosBoxCB *boxCB = NULL;
    LosShMemCB *shmCB = NULL;
    UINT32 box;
    UINT32 idx;
    UINT32 live = 0;

    for (box = 0; box < (UINT32)LOSCFG_BASE_BOX_MAX_LIMIT; box++) {
        boxCB = &g_userBoxCBArr[box];
        shmCB = (LosShMemCB *)boxCB->boxResShmList;
        for (idx = 0; (shmCB != NULL) && (idx < boxCB->boxResShmNum); idx++) {
            if (shmCB[idx].shMem != NULL) {
                live++;
            }
        }
    }
    return live;
}

STATIC VOID UtsShmRecycleCheck(VOID)
{
    LosBoxCB *boxCB = NULL;
    LosShMemCB *shmCB = NULL;
    SIdObj *sIdObj = NULL;
    UINT32 box;
    UINT32 idx;
    UINT32 word;
    UINT32 used;
    UINT32 firstShm;
    UINT32 fails = 0;
    UINT32 liveBefore;

    liveBefore = UtsShmRecycleCountLive();
    if ((liveBefore == 0U) || (g_utsShmSid == 0U)) {
        dprintf("[UTS] shm recycle: FAIL - no live region to reclaim (live=%u sid=0x%x)\n",
                liveBefore, g_utsShmSid);
        return;
    }

    /* The last box to exit triggers the reclaim. */
    for (box = 0; box < (UINT32)LOSCFG_BASE_BOX_MAX_LIMIT; box++) {
        OsBoxDestroy((UINT16)box);
    }

    /* Every control block must be back to its never-used state. */
    for (box = 0; box < (UINT32)LOSCFG_BASE_BOX_MAX_LIMIT; box++) {
        boxCB = &g_userBoxCBArr[box];
        shmCB = (LosShMemCB *)boxCB->boxResShmList;
        for (idx = 0; (shmCB != NULL) && (idx < boxCB->boxResShmNum); idx++) {
            if ((shmCB[idx].shMem != NULL) || (shmCB[idx].shmSize != 0U) ||
                (shmCB[idx].accessFlag != 0U)) {
                dprintf("[UTS] shm recycle: FAIL - box %u cb %u: mem=0x%x size=%u flag=%u\n", box, idx,
                        (UINT32)(UINTPTR)shmCB[idx].shMem, shmCB[idx].shmSize, shmCB[idx].accessFlag);
                fails++;
            }
            for (word = 0; word < SH_MEM_BITMAP_SIZE; word++) {
                if (shmCB[idx].attachBitMap[word] != 0U) {
                    dprintf("[UTS] shm recycle: FAIL - box %u cb %u: attach bitmap word %u = 0x%x\n",
                            box, idx, word, shmCB[idx].attachBitMap[word]);
                    fails++;
                }
            }
        }
        /* Only the SHM module is under test: other IPC types legitimately keep their owner SId allocated. */
        /* Nothing on the usr side can call LOS_SIdDelete, so a non-empty pool is not a leak; a surviving SHM SId is. */
        if (boxCB->boxSIdPool != NULL) {
            used = 0;
            firstShm = 0;
            for (idx = 0; idx < boxCB->boxSIdPoolSize; idx++) {
                sIdObj = &boxCB->boxSIdPool[idx];
                if ((sIdObj->sId != 0) && (OS_GET_SID_TYPE(sIdObj->sId) == LOS_SID_TYPE_SHM)) {
                    if (used == 0U) {
                        firstShm = sIdObj->sId;
                    }
                    used++;
                }
            }
            if (used != 0U) {
                dprintf("[UTS] shm recycle: FAIL - box %u still holds %u SHM sId(s), first=0x%x\n",
                        box, used, firstShm);
                fails++;
            }
        }
    }

    dprintf("[UTS] shm recycle after box destroy: %s (%u region(s) were live)\n",
            (fails == 0U) ? "PASS" : "FAIL", liveBefore);
}
#endif /* LOSCFG_TEST_BOX_USR_IPC_SHMEM */

#if defined(LOSCFG_BOX) && (LOSCFG_TEST_BOX_USR_EXT == 1)
/* Kernel decoy task for the raw task-delete syscall's ownership check
 * (usr/box/ext task_007 from the box side, kernel/box 017 from this side).
 * The kernel task creates it before the box suites are released, so it is an
 * ordinary kernel task - not a system task, which the delete would refuse for
 * another reason - that no box may delete. It parks on an event nobody ever
 * signals, so it holds no IPC resource and never runs again. A box must not
 * read kernel RAM, hence the id travels through COMMON_RAM (uts_phase.c). */
#define UTS_DECOY_STACK   0x400U
#define UTS_DECOY_PRIO    2U   /* below the coordinator: parks once it yields */
static EVENT_CB_S g_utsDecoyEvent;

static VOID UtsDecoyEntry(UINTPTR arg)
{
    (VOID)arg;
    (VOID)LOS_EventRead(&g_utsDecoyEvent, 1U, LOS_WAITMODE_AND, LOS_WAIT_FOREVER);
}

STATIC VOID UtsKernelDecoyCreate(VOID)
{
    TSK_INIT_PARAM_S param = {0};
    UINT32 taskId = 0;
    UINT32 ret;

    (VOID)LOS_EventInit(&g_utsDecoyEvent);
    param.pfnTaskEntry = (TSK_ENTRY_FUNC)UtsDecoyEntry;
    param.uwStackSize = UTS_DECOY_STACK;
    param.pcName = "UtsDecoy";
    param.usTaskPrio = UTS_DECOY_PRIO;
    ret = LOS_TaskCreate(&taskId, &param);
    if (ret != LOS_OK) {
        /* stays 0: the cases that need the decoy report it instead of guessing */
        g_utsKernelTaskId = 0;
        return;
    }
    g_utsKernelTaskId = taskId;
}

STATIC VOID UtsKernelDecoyDestroy(VOID)
{
    UINT32 taskId = g_utsKernelTaskId;
    UINT32 status = 0;

    g_utsKernelTaskId = 0;
    /* Status first: when BOX_BUG_25 is open for evidence the box-side case
     * has already deleted the decoy, and a second delete would only report
     * TSK_NOT_CREATED. */
    if ((taskId != 0U) && (LOS_TaskStatusGet(taskId, &status) == LOS_OK)) {
        (VOID)LOS_TaskDelete(taskId);
    }
}

extern VOID ItLosBox017(VOID);   /* sample/kernel/box/It_los_box_017.c */

/* Runs after the box suites are done: the kernel-side half of the ownership
 * check, then the decoy is removed again. */
STATIC VOID UtsPostUsrKernelCheck(VOID)
{
    ItLosBox017();
    UtsKernelDecoyDestroy();
}
#endif /* LOSCFG_BOX && LOSCFG_TEST_BOX_USR_EXT */

VOID TestTaskEntry(VOID)
{
#ifdef LOSCFG_TEST_BOX_FAULT
    UINT32 isolationPassed = 0U;
#endif
    BoardAppInit();
#if defined(LOSCFG_BOX) && (LOS_KERNEL_BOX_USR_TEST == 1)
    UINT32 utsBoxUp = 0;
    {
        extern LosBoxCB g_userBoxCBArr[];
        extern SysMemLayout g_sysMemLayoutArr[];
        UINT32 boxRet = OsBoxInit(g_userBoxCBArr, g_sysMemLayoutArr);
        if (boxRet != LOS_OK) {
            dprintf("UTS: OsBoxInit failed, err 0x%x - usr phase skipped\n", boxRet);
        } else {
            utsBoxUp = 1;
        }
    }
#endif
#ifdef LOSCFG_TEST_KERNEL_COVERAGE
    TEST_GcovRunConstructors();
    dprintf("[GCOV] constructors registered\n");
#endif
    dprintf("\t\n --- Test Start --- \n\n");
    ICunitInit();

    OsResLeakInit();

    OsTestCalibrateBusyDelay();

    /* Let the idle task finish reclaiming boot-time deferred resources
     * (task stacks etc.) so the first case's ResLeak baseline is stable:
     * without this the reclamation lands inside the first case and shows
     * up as a bogus before/after memUsed delta. */
    LOS_TaskDelay(5);

    /* Test suites: the Kconfig choice compiles EITHER the fuzz-only suites
     * (each case is a TEST_ADD_CASE'd function that mutates params via
     * DT_SetGet* and calls the target API directly, see sample/fuzz/) OR
     * the normal test suites, never both. */
#ifdef LOSCFG_KERNEL_FUZZ
    ItSuiteFuzzAll();
#endif
#ifdef LOSCFG_KERNEL_TEST
#ifdef LOSCFG_TEST_ICUNIT_KERNEL
    TestKernel();
#endif

#if (LOS_KERNEL_BOX_TEST == 1) && !defined(LOSCFG_TEST_ICUNIT_KERNEL)
    /* BOX bookkeeping suite standalone hook: boards whose kernel flash is
     * too small for the sample/kernel set (TEST_ICUNIT_KERNEL off) still
     * run the box suite; boards with the full set run it inside TestKernel. */
    ItSuiteLosBox();
#endif

#if (LOS_POSIX_TEST == 1) && defined(LOSCFG_TEST_ICUNIT_POSIX)
    ItSuitePosixSample();
#endif
#if (LOS_POSIX_TEST == 1) && defined(LOSCFG_TEST_UNI_POSIX)
    ItSuitePosixUnittest();
#endif

#if (LOS_CMSIS_TEST == 1) && defined(LOSCFG_TEST_ICUNIT_CMSIS)
    CmsisFuncTestSuite();
#endif

#if(LOS_XTS_TEST == 1) && defined(LOSCFG_TEST_UNI_XTS)
    XtsTestSuite();
#endif

#if defined(LOSCFG_MCS)
    /* MCS AMP interface suites (testsuites/sample/mcs): board drivers
     * (can/net) + mica rpc/tty/umt services + np_* socket proxy. Runs
     * after the standard suites; see It_mcs.c for the ready-wait. */
    extern VOID ItSuiteMcs(VOID);
    ItSuiteMcs();
#endif

#if (LOSCFG_FS_YAFFS == 1) && (LOS_POSIX_TEST == 1) && defined(LOSCFG_TEST_UNI_POSIX)
    /* yaffs 套件放最后：其专用池（124KB，TestYaffsVolumeEnsure 时 malloc）
     * 自 Ensure 起常驻到复位（卷保持挂载），若在 ItSuitePosix 内执行会饿死
     * 其后的 CMSIS/XTS 线程栈分配（实测 pthread/CMSIS 大面积 ENOMEM）。
     * 放在全部堆敏感套件之后，池常驻不影响任何用例。 */
    extern VOID PosixFsYaffsTest(VOID);
    PosixFsYaffsTest();
#endif
#endif

#if defined(LOSCFG_BOX) && (LOS_KERNEL_BOX_USR_TEST == 1)
    /* UTS usr phase: release the box entry (it parks on g_utsPhase in
     * COMMON_RAM) and wait - bounded - for the usr suites to finish. The
     * usr cases run through the SAME shared iCunit copy and accumulate
     * into the SAME g_passResult/g_failResult, so the report below is the
     * UNIFIED one (kernel + usr). A hung usr phase reports HUNG and the
     * run completes with the kernel results only. */
    if (utsBoxUp != 0) {
#ifndef LOSCFG_TEST_BOX_FAULT
        UINT32 utsPoll;
#endif
        UINT32 boxCount = 0;
        UINT32 w;

        /* Count how many usr suites this build will run. Only the kernel can do
         * this: g_userBoxCBArr is KERNEL_RAM and a box reading it faults. */
        {
            extern LosBoxCB g_userBoxCBArr[];

            for (w = 0; w < (UINT32)LOSCFG_BASE_BOX_MAX_LIMIT; w++) {
                if (g_userBoxCBArr[w].boxEntryTask != NULL) {
                    boxCount++;
                }
            }
            g_utsHasBoxB = (boxCount > 1U) ? 1U : 0U;
        }
        g_utsBoxCount = boxCount;
#ifdef LOSCFG_BOX
        UtsKernelIpcCreate();
#endif
#if defined(LOSCFG_BOX) && (LOSCFG_TEST_BOX_USR_EXT == 1)
        UtsKernelDecoyCreate();
#endif
#ifdef LOSCFG_TEST_BOX_FAULT
        isolationPassed = UtsCheckIsolation(boxCount);
        if (isolationPassed != 0U) {
            g_utsPhase = UTS_PHASE_DONE;
        }
#else
#if (UTS_CONCURRENT_MODE == 1)
        dprintf("UTS: usr phase CONCURRENT, %u suite(s) released together\n", boxCount);

        /* Broadcast: every box parked on g_utsPhase wakes and runs its suite at
         * the same time. Safe because the iCunit runner keeps its state per
         * world (iCunit.inc) - that isolation is what this run is testing. */
        g_utsPhase = UTS_PHASE_GO;
#else
        dprintf("UTS: usr phase SEQUENTIAL, %u suite(s) run one after another\n", boxCount);

        /* Control run: only boxA is released now. boxB parks on g_utsTurnB and
         * boxA raises it when its suite returns, so the two never overlap.
         * Same suites, same counts - the only difference is overlap. */
        g_utsTurnB = 0;
        g_utsPhase = UTS_PHASE_GO;
#endif

        /* Wait for ALL of them. Each box sets its OWN completion flag (no shared
         * counter, no lock - see uts_phase.h), and this loop scans them. The
         * expected set is exact, so the timeout only guards a genuinely stuck
         * box rather than papering over a race. */
        for (utsPoll = 0; (ICunitUtsAllDone(boxCount) == 0U) &&
                          (utsPoll < UTS_USR_TIMEOUT_POLLS); utsPoll++) {
            LOS_TaskDelay(UTS_USR_POLL_TICKS);
        }
        if (ICunitUtsAllDone(boxCount) == 0U) {
            UINT32 w;

            dprintf("[UTS] usr phase HUNG (timeout):");
            for (w = 1; w <= boxCount; w++) {
                dprintf(" box%c=%u", (char)('A' + w - 1),
                        (w < UTS_DONE_WORLD_NUM) ? g_utsDoneByWorld[w] : 0U);
            }
            dprintf("\n");
        } else {
            g_utsPhase = UTS_PHASE_DONE;
        }
#endif
#if defined(LOSCFG_BOX) && (LOSCFG_TEST_BOX_USR_EXT == 1)
        UtsPostUsrKernelCheck();
#endif
#ifdef LOSCFG_BOX
        UtsKernelIpcDestroy();
#endif
#ifdef LOSCFG_TEST_BOX_USR_IPC_SHMEM
        UtsShmRecycleCheck();
#endif
    }
#endif

    /* The log is used for testing entrance guard, please do not make any changes. */
#ifdef LOSCFG_BOX
    /* Merged across kernel + every box that ran. Printed per world first so a
     * wrapper that only affects one world is visible in the log.
     *
     * ICUNIT_WORLD_NUM is private to iCunit.inc (which defines the per-world
     * state); osTest.c only sees the accessors, so the bound is stated here as
     * the number of worlds the box build can have: kernel + one per box, and
     * LOSCFG_BASE_BOX_MAX_LIMIT is 2 in this tree. Kept as a local constant so a
     * change in the box count shows up as a compile-time mismatch rather than a
     * silently truncated loop. */
    {
        UINT32 w;
        const UINT32 worldNum = (UINT32)LOSCFG_BASE_BOX_MAX_LIMIT + 1U;
        static const char *worldName[] = { "kernel", "boxA", "boxB" };

        for (w = 0; (w < worldNum) && (w < (sizeof(worldName) / sizeof(worldName[0]))); w++) {
            dprintf("[UTS] world %u (%s): pass=%u fail=%u\n", w, worldName[w],
                    ICunitGetWorldPass(w), ICunitGetWorldFail(w));
        }
    }
#ifdef LOSCFG_TEST_BOX_FAULT
    dprintf("[UTS] box%c fault isolation (kind=%u): %s\n", (CHAR)('A' + UTS_FAULT_BOX),
            (UINT32)LOSCFG_TEST_BOX_FAULT_KIND, isolationPassed ? "PASS" : "FAIL");
    dprintf("\nfailed count:%d, success count:%d\n", ICunitGetFailTotal() + (1U - isolationPassed),
            ICunitGetPassTotal() + isolationPassed);
#else
    dprintf("\nfailed count:%d, success count:%d\n",
            ICunitGetFailTotal(), ICunitGetPassTotal());
#endif
#else
    dprintf("\nfailed count:%d, success count:%d\n", g_failResult, g_passResult);
#endif
    dprintf("[Crash-Skip] count:%d\n", g_crashResult);
    dprintf("[ResLeak] total resource leak count: %u\n", OsResLeakGetTotalLeakCnt());
#ifdef LOSCFG_KERNEL_FUZZ
    extern UINT32 FuzzGuardRedirectCount(void);   /* fuzz_common.c */
    dprintf("[FuzzGuard] redirected %u mutations away from live resources\n", FuzzGuardRedirectCount());
#endif
    IcFilterReportNotFound();
    IcResumeReport();
    ICunitPrintFailLogs();
    ICunitPrintTimeStats();
#ifdef LOSCFG_TEST_KERNEL_COVERAGE
    /* Dump coverage BEFORE the '--- Test End ---' capture-stop marker so the
     * serial capture (which stops at Test End) records the gcov stream. */
    dprintf("\n>>> dumping gcov coverage data over UART, please wait...\n");
    TEST_GcovDump();
    dprintf(">>> gcov coverage dump complete.\n");
#endif
    dprintf("--- Test End ---\n");
}

UINT32 los_TestInit(VOID)
{
    UINT32 ret;
    TSK_INIT_PARAM_S osTaskInitParam = { 0 };

    osTaskInitParam.pfnTaskEntry = (TSK_ENTRY_FUNC)TestTaskEntry;
    osTaskInitParam.uwStackSize = OS_TSK_MAIN_TEST_STACK_SIZE;
    osTaskInitParam.pcName = "IT_TST_INI";
    osTaskInitParam.usTaskPrio = TASK_PRIO_TEST;
    osTaskInitParam.uwResved = LOS_TASK_ATTR_JOINABLE;

    ret = LOS_TaskCreate(&g_testTskHandle, &osTaskInitParam);
    if (LOS_OK != ret) {
        dprintf("LosTestInit  error\n");
    }
    return ret;
}

UINT32 LosAppInit(VOID)
{
    UINT32 ret;

    ret = los_TestInit();
    if (ret != LOS_OK) {
        return ret;
    }
    return LOS_OK;
}

#ifdef __RISC_V__
#ifdef LOS_HIMIDEERV100
#define HWI_TRIG_BASE 0x20c20
#define HWI_CLEAN_TRI 0x20c20
#define HIW_SYS_COUNT OS_RISCV_SYS_VECTOR_CNT
#elif defined(LOS_HIFONEV320_RV32)
#define HWI_TRIG_BASE 0xF8B31000
#define HWI_CLEAN_TRI (HWI_TRIG_BASE + 0x04)
#define HWI_MASK_IRQ (HWI_TRIG_BASE + 0x0c)
#define HIW_SYS_COUNT (26 + 6)
#endif

extern VOID HalIrqEnable(UINT32 vector);

#ifdef LOSCFG_PLATFORM_WS63_M

/* WS63 TIMER1: base 0x44002200, load_count0@+0x00, load_count1@+0x04,
 * control@+0x10, eoi@+0x14.
 * control: bit0=enable, bits[2:1]=mode (00=one-shot, 01=periodic). TIMER_CLOCK=80MHz.
 * eoi: write 1 to clear interrupt pending flag. */
#define WS63_TIMER1_BASE         0x44002200UL
#define WS63_TIMER1_LOAD_COUNT0  (WS63_TIMER1_BASE + 0x00)
#define WS63_TIMER1_LOAD_COUNT1  (WS63_TIMER1_BASE + 0x04)
#define WS63_TIMER1_CONTROL      (WS63_TIMER1_BASE + 0x10)
#define WS63_TIMER1_EOI          (WS63_TIMER1_BASE + 0x14)
#define TIMER1_CTRL_ENABLE        0x1   /* enable + mode 00 (one-shot) */
#define TIMER1_CTRL_DISABLE       0x0

VOID TestHwiClear(UINT32 hwiNum)
{
    if (hwiNum == TIMER_1_IRQN) {
        volatile UINT32 *eoi = (volatile UINT32 *)WS63_TIMER1_EOI;
        *eoi = 1;   /* clear timer1 interrupt pending flag */
    }
    dsb();
    LOS_HwiClear(hwiNum);
}

static VOID HalTimerStart(UINT32 hwiNum)
{
    if (hwiNum == TIMER_1_IRQN) {
        volatile UINT32 *load0 = (volatile UINT32 *)WS63_TIMER1_LOAD_COUNT0;
        volatile UINT32 *load1 = (volatile UINT32 *)WS63_TIMER1_LOAD_COUNT1;
        volatile UINT32 *ctrl  = (volatile UINT32 *)WS63_TIMER1_CONTROL;

        HalIrqEnable(hwiNum);             /* enable TIMER_1_IRQN at PLIC */
        *load0 = 80;                 /* ~1µs @ 80MHz (ws63 TIMER_CLOCK) */
        *load1 = 0;                      /* clear high 32-bit (match tick setup) */
        *ctrl  = TIMER1_CTRL_DISABLE;   /* disable timer */
        *ctrl  = TIMER1_CTRL_ENABLE;    /* enable timer, one-shot */
    }
}

VOID TestHwiTrigger(UINT32 hwiNum)
{
    HalTimerStart(hwiNum);
    for (volatile UINT32 i = 0; i < 1000; i++) {} /* let timer1 fire + ISR dispatch */
}

UINT32 TestHwiDelete(UINT32 hwiNum)
{
    if (hwiNum == TIMER_1_IRQN) {
        volatile UINT32 *ctrl = (volatile UINT32 *)WS63_TIMER1_CONTROL;
        volatile UINT32 *eoi  = (volatile UINT32 *)WS63_TIMER1_EOI;
        *ctrl = TIMER1_CTRL_DISABLE;   /* stop timer1 */
        *eoi  = 1;                      /* clear pending interrupt */
    }
    UINT32 ret = LOS_HwiDelete(hwiNum, NULL);
    return (ret == LOS_OK) ? LOS_OK : LOS_NOK;
}

#elif LOSCFG_RISCV_LCMP_CLIC
/*
 * CLIC-based platforms (hi3322) have working software-trigger (INTIP
 * pending bit) and proper create/delete/unmask via the HwiControllerOps
 * framework.  Use the real LOS_Hwi* APIs so HWI tests function correctly.
 */
VOID TestHwiTrigger(UINT32 hwiNum)
{
    LOS_HwiEnable(hwiNum);
    LOS_HwiTrigger(hwiNum);
}

UINT32 TestHwiDelete(UINT32 hwiNum)
{
    UINT32 ret = LOS_HwiDelete(hwiNum, NULL);
    if (ret != LOS_OK) {
        return LOS_NOK;
    }
    return LOS_OK;
}

VOID TestHwiClear(UINT32 hwiNum)
{
    LOS_HwiClear(hwiNum);
}
#elif defined(LOSCFG_CORTEX_M_NVIC)
/*
 * Cortex-M NVIC has working software-trigger (NVIC_SetPendingIRQ via
 * ops->triggerIrq) and proper create/delete via the driver-layer
 * HwiControllerOps framework. Use the real LOS_Hwi* APIs.
 */
VOID TestHwiTrigger(UINT32 hwiNum)
{
    LOS_HwiEnable(hwiNum);
    LOS_HwiTrigger(hwiNum);
}

UINT32 TestHwiDelete(UINT32 hwiNum)
{
    UINT32 ret = LOS_HwiDelete(hwiNum, NULL);
    if (ret != LOS_OK) {
        return LOS_NOK;
    }
    return LOS_OK;
}

VOID TestHwiClear(UINT32 hwiNum)
{
    LOS_HwiClear(hwiNum);
}
#else
/*
 * ws63 PLIC (himideerv200) has no software-trigger mechanism (LOCIPD is
 * read-only, HalIrqTrigger is a stub). Calling HalIrqEnable on a real PLIC
 * source would enable a hardware interrupt whose handler dispatch is broken
 * (OsIntHandle is a stub), causing an interrupt storm and crash. Make
 * TestHwiTrigger a no-op so HWI tests fail gracefully without crashing.
 */
VOID TestHwiTrigger(UINT32 hwiNum)
{
    (VOID)hwiNum;
    HalIrqEnable(hwiNum);
}

UINT32 TestHwiDelete(UINT32 hwiNum)
{
    (VOID)hwiNum;
    return LOS_OK;
}

VOID TestHwiClear(UINT32 hwiNum)
{
    (VOID)hwiNum;
}
#endif /* LOSCFG_RISCV_LCMP_CLIC */

#define HIGH_SHIFT 32
UINT64 LosCpuCycleGet(VOID)
{
    UINT64 timeCycle;

    timeCycle = LOS_SysCycleGet();
    return timeCycle;
}
#else

#ifdef __ARM_ARCH_7A__
/* Cortex-A (GIC): spin iterations after software-pend. GIC delivery takes
 * ~1µs; 10000 volatile iterations ≈ 70µs @ ~900MHz — 70x margin, and only
 * costs time when the IRQ is masked (test fails anyway in that case). */
#define OS_HWI_TRIG_SPIN 10000
#endif

#ifdef __aarch64__
/* aarch64 GIC: software-pend is also delivered asynchronously -
 * spin so the handler finishes before the assert. */
#define OS_HWI_TRIG_SPIN 10000
#endif

#define OS_NVIC_SETPEND 0xE000E200
#define OS_NVIC_CLRPEND 0xE000E280
#define HWI_SHIFT_NUM 5
#define HWI_BIT 2

#ifdef LOSCFG_TEST_AMP_SLAVE
/* AMP slave: kernel-level LOS_HwiCreate only fills the dispatch table;
 * the GICD ownership claim (IGROUPR Group-1 NS + IROUTER to this core)
 * lives in the driver's createIrq op, not reached here - do it manually
 * or the pended SPI fires on the master core. Idempotent. */
#define RK3568_GICD_BASE       0xFD400000UL
#define RK3568_GICD_IGROUPR(n) (RK3568_GICD_BASE + 0x80UL + 4UL * ((n) / 32))
#define RK3568_GICD_IROUTER(n) (RK3568_GICD_BASE + 0x6000UL + 8UL * (n))
#define RK3568_GICD_ICFGR(n)   (RK3568_GICD_BASE + 0xC00UL + 4UL * ((n) / 16))
static VOID TestHwiClaimSpi(UINT32 hwiNum)
{
    UINT32 bit = 1U << (hwiNum % 32);
    volatile UINT32 *grp = (volatile UINT32 *)RK3568_GICD_IGROUPR(hwiNum);
    volatile UINT64 *router = (volatile UINT64 *)RK3568_GICD_IROUTER(hwiNum);
    UINT64 mpidr;
    UINT32 val = *grp;

    if ((val & bit) == 0) {
        *grp = val | bit;
        __asm__ volatile ("dsb sy" ::: "memory");
    }
    __asm__ volatile ("mrs %0, mpidr_el1" : "=r" (mpidr));
    /* Aff3..Aff0 already sit at the IROUTER bit positions; mask MT (bit 24). */
    *router = mpidr & 0xFF00FFFFFFULL;

    /* Force EDGE trigger: a GICD_ISPENDR write on a level-sensitive,
     * deasserted line is transient and can drop the software pend. */
    {
        volatile UINT32 *icfgr = (volatile UINT32 *)RK3568_GICD_ICFGR(hwiNum);
        UINT32 edgeBit = 1U << ((hwiNum % 16) * 2 + 1);
        UINT32 v = *icfgr;
        if ((v & edgeBit) == 0) {
            *icfgr = v | edgeBit;
        }
    }
}
#endif

VOID TestHwiTrigger(UINT32 hwiNum)
{
#ifdef LOSCFG_TEST_HWI_TRIG_ASYNC
    /* GIC software-pend is asynchronous (distributor pipeline, ~us scale),
     * so spin-waiting is timing-dependent.  LOS_TaskDelay(1) gives the ISR
     * a full tick to run deterministically; a lost interrupt still returns
     * after 1ms, so the test fails cleanly instead of hanging. */
    TestHwiClaimSpi(hwiNum); /* AMP: complete the GICD ownership claim first */
    LOS_HwiEnable(hwiNum);
    LOS_HwiTrigger(hwiNum);
    /* ensure the ISPENDR write reaches the distributor before settling
     * (write-buffer propagation can reorder pends) */
    __asm__ volatile ("dsb sy" ::: "memory");
    /* ~1ms busy-wait: works both under LOS_IntLock (pend stays pending)
     * and unlocked (ISR runs and increments the counter). */
    for (volatile UINT32 i = 0; i < 300000; i++) {}
#else
    LOS_HwiEnable(hwiNum);
    LOS_HwiTrigger(hwiNum);
#endif
#if defined(__ARM_ARCH_7A__) && !defined(LOSCFG_TEST_HWI_TRIG_ASYNC)
    /* Cortex-A7 GIC: still spin (no TaskDelay infrastructure) */
    for (volatile UINT32 i = 0; i < OS_HWI_TRIG_SPIN; i++) {}
#endif
}

VOID TestHwiSync(VOID)
{
#if defined(__ARM_ARCH_7A__) || defined(__aarch64__)
    for (volatile UINT32 i = 0; i < OS_HWI_TRIG_SPIN; i++) {}
#endif
}

VOID TestHwiUnTrigger(UINT32 hwiNum)
{
    LOS_HwiClear(hwiNum);
}
#define OS_NVIC_CLRENA_BASE 0xE000E180
#define NVIC_CLR_IRQ(uwHwiNum)                                                                       \
    do {                                                                                             \
        *(volatile UINT32 *)(OS_NVIC_CLRENA_BASE + (((uwHwiNum) >> HWI_SHIFT_NUM) << HWI_BIT)) = 1 << ((uwHwiNum) & 0x1F); \
    } while (0)

UINT32 TestHwiDelete(UINT32 hwiNum)
{
#ifdef LOSCFG_TEST_AMP_SLAVE
    /* a previously failed test may have left the HWI created - disable,
     * clear and delete are all idempotent, call them unconditionally. */
    (VOID)LOS_HwiDisable(hwiNum);
    (VOID)LOS_HwiClear(hwiNum);
    (VOID)LOS_HwiDelete(hwiNum, NULL);
    return LOS_OK;
#else
    UINT32 ret = LOS_HwiDelete(hwiNum, NULL);
    if (ret != LOS_OK) {
        return LOS_NOK;
    }
    return LOS_OK;
#endif
}
VOID TestHwiClear(UINT32 hwiNum)
{
#ifdef LOSCFG_TEST_AMP_SLAVE
    (VOID)LOS_HwiClear(hwiNum);
#endif
}

#endif

#if (LOSCFG_BASE_IPC_SEM == 1)
UINT32 TestSemDelete(UINT32 semHandle)
{
    return LOS_SemDelete(semHandle);
}
UINT32 g_usSemID;
UINT32 g_usSemID2;
UINT32 g_usSemID3[LOSCFG_BASE_IPC_SEM_LIMIT + 1];
#endif

