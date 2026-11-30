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

#ifdef LOSCFG_KERNEL_TEST
/* Test build: LosAppInit is provided by testsuites/src/osTest.c; the demo task
 * below is compiled out. */
extern UINT32 LosAppInit(VOID);
#else /* !LOSCFG_KERNEL_TEST */
static UINT32 g_helloworldTaskId;

#ifdef LOSCFG_BOX
#if (LOSCFG_BASE_IPC_EVENT == 1)
/* Cross-domain SID event: the kernel creates it in the kernel event table,
 * writes a bit, and publishes the handle in R2 for boxA to read and write. */
LITE_OS_SEC_USER_RO_DATA volatile UINT32 g_kSharedEvtSId = 0;

static VOID KernelSharedEventSetup(VOID)
{
    UINT32 sId = 0;

    if (LOS_EventCreate(&sId) != LOS_OK) {
        printf("kernel shared event: create FAILED\n");
        return;
    }
    if (LOS_EventWriteWithSId(sId, 0x1U) != LOS_OK) {
        printf("kernel shared event: write FAILED\n");
        return;
    }
    /* publish last: boxA treats a non-zero handle as "ready to read 0x1" */
    g_kSharedEvtSId = sId;
    printf("kernel shared event: sId=0x%x\n", sId);
}
#endif
#endif

/* Kernel-context baseline suite: drives the IPC and heap APIs from kernel
 * context in both builds. */

#if (LOSCFG_BASE_IPC_MUX == 1)
/* create -> recursive pend (muxCount) -> post x2 -> delete -> stale reject */
static UINT32 KernelMuxTest(VOID)
{
    UINT32 mux = 0;
    UINT32 bad = 0;

    if (LOS_MuxCreate(&mux) != LOS_OK) {
        printf("kernel mux create FAILED\n");
        return 1;
    }
    /* recursive acquire: muxCount must reach 2 */
    if ((LOS_MuxPend(mux, LOS_WAIT_FOREVER) != LOS_OK) ||
        (LOS_MuxPend(mux, LOS_NO_WAIT) != LOS_OK)) {
        printf("kernel mux pend FAILED\n");
        bad++;
    }
    /* deleting a still-held mux must be refused */
    if (LOS_MuxDelete(mux) != LOS_ERRNO_MUX_PENDED) {
        printf("kernel mux delete-while-held not refused\n");
        bad++;
    }
    /* release all the way down to 0, then the delete must go through */
    if ((LOS_MuxPost(mux) != LOS_OK) || (LOS_MuxPost(mux) != LOS_OK)) {
        printf("kernel mux post FAILED\n");
        bad++;
    }
    if (LOS_MuxDelete(mux) != LOS_OK) {
        printf("kernel mux delete FAILED\n");
        bad++;
    }
    /* the handle must stop resolving once deleted */
    if (LOS_MuxPend(mux, LOS_NO_WAIT) == LOS_OK) {
        printf("kernel mux stale handle accepted\n");
        bad++;
    }
    return bad;
}
#endif

#if (LOSCFG_BASE_IPC_SEM == 1)
/* count-0 pend must time out, count-1 pend must take it immediately */
static UINT32 KernelSemTest(VOID)
{
    UINT32 sem = 0;
    UINT32 bad = 0;

    if (LOS_SemCreate(0, &sem) != LOS_OK) {
        printf("kernel sem create FAILED\n");
        return 1;
    }
    if (LOS_SemPend(sem, 100) != LOS_ERRNO_SEM_TIMEOUT) {
        printf("kernel sem count-0 pend did not time out\n");
        bad++;
    }
    if ((LOS_SemPost(sem) != LOS_OK) || (LOS_SemPend(sem, LOS_NO_WAIT) != LOS_OK)) {
        printf("kernel sem post/pend FAILED\n");
        bad++;
    }
    if (LOS_SemDelete(sem) != LOS_OK) {
        printf("kernel sem delete FAILED\n");
        bad++;
    }
    if (LOS_SemPend(sem, LOS_NO_WAIT) == LOS_OK) {
        printf("kernel sem stale handle accepted\n");
        bad++;
    }
    return bad;
}
#endif

#if (LOSCFG_BASE_IPC_QUEUE == 1)
/* one write/read roundtrip with a payload check, then delete + stale reject */
static UINT32 KernelQueueTest(VOID)
{
    UINT32 qid = 0;
    UINT32 msgOut = 0xA5A51234U;
    UINT32 msgIn = 0;
    UINT32 readSize = sizeof(UINT32);
    UINT32 bad = 0;

    if (LOS_QueueCreate("kbaseq", 4, &qid, 0, sizeof(UINT32)) != LOS_OK) {
        printf("kernel queue create FAILED\n");
        return 1;
    }
    if ((LOS_QueueWriteCopy(qid, &msgOut, sizeof(UINT32), LOS_NO_WAIT) != LOS_OK) ||
        (LOS_QueueReadCopy(qid, &msgIn, &readSize, LOS_NO_WAIT) != LOS_OK) ||
        (msgIn != msgOut) || (readSize != sizeof(UINT32))) {
        printf("kernel queue roundtrip FAILED (in 0x%x size %u)\n", msgIn, readSize);
        bad++;
    }
    if (LOS_QueueDelete(qid) != LOS_OK) {
        printf("kernel queue delete FAILED\n");
        bad++;
    }
    if (LOS_QueueWriteCopy(qid, &msgOut, sizeof(UINT32), LOS_NO_WAIT) == LOS_OK) {
        printf("kernel queue stale handle accepted\n");
        bad++;
    }
    return bad;
}
#endif

/* Kernel system heap: alloc/pattern/free/re-alloc, so the free list cycles. */
static UINT32 KernelMemTest(VOID)
{
    VOID *blkA;
    VOID *blkB;
    UINT32 i;
    UINT32 bad = 0;

    blkA = LOS_MemAlloc(OS_SYS_MEM_ADDR, 128);
    blkB = LOS_MemAlloc(OS_SYS_MEM_ADDR, 256);
    if ((blkA == NULL) || (blkB == NULL)) {
        printf("kernel heap alloc FAILED (%p %p)\n", blkA, blkB);
        if (blkA != NULL) {
            (VOID)LOS_MemFree(OS_SYS_MEM_ADDR, blkA);
        }
        if (blkB != NULL) {
            (VOID)LOS_MemFree(OS_SYS_MEM_ADDR, blkB);
        }
        return 1;
    }
    for (i = 0; i < (128U / sizeof(UINT32)); i++) {
        ((UINT32 *)blkA)[i] = 0x5A5A0000U | i;
    }
    for (i = 0; i < (128U / sizeof(UINT32)); i++) {
        if (((UINT32 *)blkA)[i] != (0x5A5A0000U | i)) {
            printf("kernel heap pattern mismatch at %u\n", i);
            bad++;
            break;
        }
    }
    if ((LOS_MemFree(OS_SYS_MEM_ADDR, blkB) != LOS_OK) ||
        (LOS_MemFree(OS_SYS_MEM_ADDR, blkA) != LOS_OK)) {
        printf("kernel heap free FAILED\n");
        bad++;
    }
    blkA = LOS_MemAlloc(OS_SYS_MEM_ADDR, 256);
    if (blkA == NULL) {
        printf("kernel heap re-alloc FAILED\n");
        bad++;
    } else if (LOS_MemFree(OS_SYS_MEM_ADDR, blkA) != LOS_OK) {
        printf("kernel heap re-free FAILED\n");
        bad++;
    }
    return bad;
}

#if (LOSCFG_MEM_MUL_POOL == 1)
/* Multi-pool registry walk: a second pool forces the overlap check to run. */
#define KMP_SIZE 1024U
static UINT32 g_kmpBuf[KMP_SIZE / sizeof(UINT32)];

static UINT32 KernelMultiPoolTest(VOID)
{
    VOID *poolA = (VOID *)g_kmpBuf;
    VOID *overlap;
    VOID *blk;
    UINT32 bad = 0;

    /* 1. second pool registers -> walks past the kernel heap, no overlap */
    if (LOS_MemInit(poolA, KMP_SIZE) != LOS_OK) {
        printf("kernel multipool init FAILED\n");
        return 1;
    }

    /* 2. the newly registered pool is actually usable */
    blk = LOS_MemAlloc(poolA, 64);
    if (blk == NULL) {
        printf("kernel multipool alloc FAILED\n");
        bad++;
    } else if (LOS_MemFree(poolA, blk) != LOS_OK) {
        printf("kernel multipool free FAILED\n");
        bad++;
    }

    /* 3. an overlapping registration must be rejected; it scribbles a lock id
     *    at +512, but A's pool header is untouched and the re-init repairs it. */
    overlap = (VOID *)((UINTPTR)poolA + (KMP_SIZE / 2U));
    if (LOS_MemInit(overlap, KMP_SIZE / 2U) == LOS_OK) {
        printf("kernel multipool overlap NOT detected\n");
        bad++;
    }

    /* 4. unlink A; 5. re-register it - a stale link would fail as overlap */
    if (LOS_MemDeInit(poolA) != LOS_OK) {
        printf("kernel multipool deinit FAILED\n");
        bad++;
    } else if (LOS_MemInit(poolA, KMP_SIZE) != LOS_OK) {
        printf("kernel multipool re-init FAILED\n");
        bad++;
    } else {
        (VOID)LOS_MemDeInit(poolA);
    }
    return bad;
}
#endif /* LOSCFG_MEM_MUL_POOL */

static volatile UINT32 g_kChildRan = 0;

static UINT32 KernelChildTask(UINT32 arg)
{
    (void)arg;
    g_kChildRan++;
    /* Drive the non-running arm of LOS_TaskDelete (OsTaskStackFree). */
    (void)LOS_TaskDelay(2000);
    return LOS_OK;
}

/* Kernel dynamic-task create/delete cycles: three rounds must not leak. */
static UINT32 KernelTaskTest(VOID)
{
    TSK_INIT_PARAM_S param = {0};
    UINT32 tid;
    UINT32 round;
    UINT32 bad = 0;

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)KernelChildTask;
    param.usTaskPrio = 4;    /* above HelloworldTask(5), so it runs at once */
    param.pcName = "kernelChild";
    param.uwStackSize = LOSCFG_BASE_CORE_TSK_MIN_STACK_SIZE;

    g_kChildRan = 0;
    for (round = 0; round < 3U; round++) {
        tid = 0;
        if (LOS_TaskCreate(&tid, &param) != LOS_OK) {
            printf("kernel task create round %u FAILED\n", round);
            bad++;
            break;
        }
        (void)LOS_TaskDelay(2);        /* let the child run and park */
        if (LOS_TaskDelete(tid) != LOS_OK) {
            printf("kernel task delete round %u FAILED\n", round);
            bad++;
            break;
        }
    }
    if (g_kChildRan != 3U) {
        printf("kernel child ran %u/3\n", g_kChildRan);
        bad++;
    }
    return bad;
}

static VOID KernelBaselineTest(VOID)
{
    UINT32 bad = 0;

#if (LOSCFG_BASE_IPC_MUX == 1)
    bad += KernelMuxTest();
#endif
#if (LOSCFG_BASE_IPC_SEM == 1)
    bad += KernelSemTest();
#endif
#if (LOSCFG_BASE_IPC_QUEUE == 1)
    bad += KernelQueueTest();
#endif
    bad += KernelMemTest();
#if (LOSCFG_MEM_MUL_POOL == 1)
    bad += KernelMultiPoolTest();
#endif
    bad += KernelTaskTest();

    if (bad == 0U) {
        printf("kernel baseline test OK\n");
    } else {
        printf("kernel baseline test FAIL (%u)\n", bad);
    }
}

#ifdef LOSCFG_BASE_CORE_SWTMR
/* Kernel-context software timer coverage: plain kernel id space and the kernel
 * pool; the handler must run in the kernel swtmr task, never in a box. */
static volatile UINT32 g_kSwtPeriod = 0;
static volatile UINT32 g_kSwtOnce = 0;
static volatile UINT32 g_kSwtInBox = 0;

static VOID KernelSwtHandler(UINTPTR arg)
{
    g_kSwtPeriod += (UINT32)arg;
#ifdef LOSCFG_BOX
    if (OsGetCurBoxCB() != NULL) {
        g_kSwtInBox++;    /* a kernel timer's callback must never run in a box */
    }
#endif
}

static VOID KernelSwtOnceHandler(UINTPTR arg)
{
    (void)arg;
    g_kSwtOnce++;
}

static VOID KernelSwtmrTest(VOID)
{
    UINT32 idP = 0;
    UINT32 idO = 0;
    UINT32 ret;
    UINT32 i;
    UINT32 bad = 0;

    g_kSwtPeriod = 0;
    g_kSwtOnce = 0;
    g_kSwtInBox = 0;

    /* periodic timer: kernel pool, handler in the kernel swtmr task */
    ret = LOS_SwtmrCreate(10, LOS_SWTMR_MODE_PERIOD, KernelSwtHandler, &idP, (UINTPTR)3);
    if ((ret != LOS_OK) || (LOS_SwtmrStart(idP) != LOS_OK)) {
        printf("kernel swtmr period create/start FAILED 0x%x\n", ret);
        return;
    }
    if (idP >= LOSCFG_BASE_CORE_SWTMR_LIMIT) {
        printf("kernel swtmr id not plain: 0x%x\n", idP);
        bad++;
    }
    for (i = 0; (i < 60U) && (g_kSwtPeriod < 9U); i++) {
        (void)LOS_TaskDelay(2);
    }
    if (g_kSwtPeriod < 9U) {                 /* three firings, arg 3 each */
        printf("kernel swtmr period count %u\n", g_kSwtPeriod);
        bad++;
    }
    if (LOS_SwtmrStop(idP) != LOS_OK) {
        printf("kernel swtmr stop FAILED\n");
        bad++;
    }
    if (LOS_SwtmrDelete(idP) != LOS_OK) {
        printf("kernel swtmr delete FAILED\n");
        bad++;
    }
    /* stale handle: OsSwtmrDelete rotated timerId, so it no longer verifies */
    if (LOS_SwtmrStop(idP) != LOS_ERRNO_SWTMR_NOT_CREATED) {
        printf("kernel swtmr stale id not rejected\n");
        bad++;
    }

    /* one-shot: self-deletes back through the kernel pool */
    ret = LOS_SwtmrCreate(10, LOS_SWTMR_MODE_ONCE, KernelSwtOnceHandler, &idO, 0);
    if ((ret != LOS_OK) || (LOS_SwtmrStart(idO) != LOS_OK)) {
        printf("kernel swtmr once create/start FAILED 0x%x\n", ret);
        bad++;
    } else {
        for (i = 0; (i < 60U) && (g_kSwtOnce == 0U); i++) {
            (void)LOS_TaskDelay(2);
        }
        (void)LOS_TaskDelay(30);             /* ONCE must not re-arm */
        if (g_kSwtOnce != 1U) {
            printf("kernel swtmr once count %u\n", g_kSwtOnce);
            bad++;
        }
        if (LOS_SwtmrDelete(idO) != LOS_ERRNO_SWTMR_NOT_CREATED) {
            printf("kernel swtmr once not self-deleted\n");
            bad++;
        }
    }

    if (g_kSwtInBox != 0U) {
        printf("kernel swtmr handler ran in a box context\n");
        bad++;
    }
    if (bad == 0U) {
        printf("kernel swtmr test OK\n");
    } else {
        printf("kernel swtmr test FAIL (%u)\n", bad);
    }
}
#endif /* LOSCFG_BASE_CORE_SWTMR */

static UINT32 HelloworldTask(UINT32 arg)
{
    (void)arg;
#ifdef LOSCFG_BOX
    /* Box init runs after the scheduler starts, so the first dispatched task is
     * always a kernel task; box entries enter user mode via PendSV INUSER. */
#if (LOSCFG_BASE_IPC_EVENT == 1)
    /* Publish before OsBoxInit: boxA's first cycle must see the handle. */
    KernelSharedEventSetup();
#endif

    UINT32 ret = OsBoxInit(g_userBoxCBArr, g_sysMemLayoutArr);
    if (ret != LOS_OK) {
        printf("OsBoxInit failed! ERROR: 0x%x\n", ret);
    }

    /* Create/exit churn: a leaked TCB or kernel-stack node shows up as
     * TSK_NO_MEMORY on the next re-create. */
    {
        TSK_INIT_PARAM_S churnParam = {0};
        UINT32 churnTid;
        UINT32 cycle;
        UINT32 fails = 0;

        churnParam.pfnTaskEntry = (TSK_ENTRY_FUNC)boxBChurnEntry;
        churnParam.usTaskPrio = 0;
        churnParam.uwStackSize = LOS_BOXB_STACK_SIZE;   /* user stack size */
        churnParam.pcName = "boxBChurnTask";

        LOS_TaskDelay(2500);    /* boot-time boxB entry: 5 x (print + 300ms), then exit */
        for (cycle = 0; cycle < 5; cycle++) {
            ret = OsFirstBoxTaskCreate(&churnTid, &churnParam, g_boxbStack,
                                       &g_userBoxCBArr[LOS_BOXB_ID]);
            if (ret != LOS_OK) {
                printf("boxB churn FAILED at cycle %u, err 0x%x\n", cycle, ret);
                fails++;
                break;
            }
            LOS_TaskDelay(600);    /* the churn task prints, delays 200ms, exits */
        }
        printf("boxB churn: %u cycles, fails %u\n", cycle, fails);
    }

    /* Box lifecycle: destroy boxB then restart it, from non-boxB context
     * (OsTaskDestroy's non-current invariant). */
    {
        UINT32 lcRet;
        printf("boxB lifecycle: destroying boxB...\n");
        OsBoxDestroy(LOS_BOXB_ID);
        printf("boxB lifecycle: restarting boxB...\n");
        lcRet = OsBoxRestart(LOS_BOXB_ID);
        if (lcRet != LOS_OK) {
            printf("boxB lifecycle: restart FAILED, err 0x%x\n", lcRet);
        } else {
            printf("boxB lifecycle: restart OK, expect 'Hello boxB!' burst\n");
        }
        LOS_TaskDelay(2000);   /* let the restarted entry task print 5x (300ms each) */
    }
#endif
    /* Outside the LOSCFG_BOX block on purpose: runs in the BOX=off build too. */
    KernelBaselineTest();
#ifdef LOSCFG_BASE_CORE_SWTMR
    KernelSwtmrTest();
#endif
    while (1) {
        printf("helloworld\n");
        (void)LOS_TaskDelay(1000);
    }
    return LOS_OK; /* never reached */
}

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
#endif /* !LOSCFG_KERNEL_TEST */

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
