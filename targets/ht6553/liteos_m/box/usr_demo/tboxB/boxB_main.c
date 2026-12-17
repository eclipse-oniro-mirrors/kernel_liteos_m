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

#include "stdio.h"
#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event_sid.h"       /* LosEventCB (cfg externs below) */
#endif
#include "boxes_conf.h"
#include "boxes_res_conf.h"
#include "los_memory.h"
#include "los_debug.h"
#include "syscalls.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"   /* LosSwtmrCB / BoxSwtmrInit wiring */
#endif

#include "los_perbox_var_pri.h"

__attribute__((section(".boxB.bss"), used)) _pthread_data g_pthreadDataBoxB[LOSCFG_BOXB_TASK_LIMIT];
__attribute__((section(".boxB.data"), used)) PerboxPthreadData g_pthreadDataCbBoxB = {
    .pthreadNameNumber = 1,
    .pthreadsDataMutex = PTHREAD_MUTEX_INITIALIZER,
    .pthreadData = g_pthreadDataBoxB,
};

__attribute__((section(".boxB.data"), used)) PerboxPthreadKey g_threadKeyDataBoxB = {
    .keyLock = PTHREAD_MUTEX_INITIALIZER,
};
__attribute__((section(".boxB.data"), used)) PerboxData g_boxBData = {
    .boxId = LOS_BOXB_ID,
    .pthreadDataCb = &g_pthreadDataCbBoxB,
    .pthreadKey = &g_threadKeyDataBoxB,
};

LOS_TASK_STACK_ALIGN UINT8 g_boxbStack[LOS_BOXB_STACK_SIZE]
    __attribute__((section(".boxB.bss"), used));

/* Second boxB user stack for the kernel box suite's churn/lifecycle cases
 * (It_los_box_015/016): the boxB ENTRY owns g_boxbStack and, in test builds,
 * parks on it for the whole kernel phase, so their short-lived tasks need a
 * stack of their own. */
LOS_TASK_STACK_ALIGN UINT8 g_boxbTestStack[LOS_BOXB_STACK_SIZE]
    __attribute__((section(".boxB.bss"), used));

LITE_OS_SEC_BOX_RESSPACE LosTaskCB     g_boxbTaskCB[LOSCFG_BOXB_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosTaskStack  g_boxbKerStack[LOSCFG_BOXB_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE UINTPTR       g_boxbRecycleStack[LOSCFG_BOXB_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosMuxCB      g_boxbMuxCB[LOSCFG_BOXB_MUX_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj     g_boxbMuxEntity[LOSCFG_BOXB_MUX_LIMIT];
LITE_OS_SEC_BOX_RESSPACE SIdObj        g_boxbSIdPool[LOSCFG_BOXB_SID_LIMIT];
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
/* This box's timer pool and deferred-callback ring (2 words per item). */
LITE_OS_SEC_BOX_RESSPACE LosSwtmrCB    g_boxbSwtCB[LOSCFG_BOXB_SWT_LIMIT];
LITE_OS_SEC_BOX_RESSPACE UINTPTR       g_boxbSwtQueue[LOSCFG_BOXB_SWT_QUEUE_LEN * 2U];

/* Two timers with distinct handlers and a non-unit arg, so a mis-delivered
 * ring item shows up as a wrong counter. */
STATIC volatile UINT32 g_boxbSwtA = 0;
STATIC volatile UINT32 g_boxbSwtB = 0;
STATIC volatile UINT32 g_boxbSwtBn = 0;

STATIC VOID BoxbSwtHandlerA(UINTPTR arg)
{
    (VOID)arg;
    g_boxbSwtA++;
}

/* arg carries 100, so g_boxbSwtB must stay exactly 100 * the firing count */
STATIC VOID BoxbSwtHandlerB(UINTPTR arg)
{
    g_boxbSwtBn++;
    g_boxbSwtB += (UINT32)arg;
}
#endif /* LOSCFG_BOX && LOSCFG_BASE_CORE_SWTMR */

VOID boxBEntry(VOID)
{
    /* The box heap is brought up BY the entry task (user mode); a restart
     * re-runs this and re-registers the pool. Lifecycle: print 5 rounds, then
     * RETURN - OsUsrTaskExit deletes the task through the encoded-id path. */
    UINT32 ret = LOS_MemInit((VOID *)OS_BOXB_POOL_ADDR, (UINT32)BOXB_HEAP_SIZE);
    int i;

    if (ret != LOS_OK) {
        LOS_PrintStr("LOS_MemInit init Failed!\n");
        return;
    }
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    /* Bring up this box's swtmr task; it takes the second of the two task
     * slots permanently. */
    ret = BoxSwtmrInit(LOS_BOXB_ID, 1024);
    if (ret != LOS_OK) {
        PRINTK("boxB BoxSwtmrInit FAIL 0x%x\n", ret);
    }

    /* Two periodic timers, left RUNNING when this task returns: a timer belongs
     * to the box, not its creator, so the kernel-side destroy tears the box
     * down with both timers ticking, and the restart must re-create them. */
    g_boxbSwtA = 0;
    g_boxbSwtB = 0;
    g_boxbSwtBn = 0;
    {
        UINT32 idA = 0;
        UINT32 idB = 0;
        UINT32 r1;
        UINT32 r2;
        UINT32 r3;
        UINT32 r4;

        r1 = LOS_SwtmrCreate(200, LOS_SWTMR_MODE_PERIOD, BoxbSwtHandlerA, &idA, 0);
        r2 = LOS_SwtmrCreate(200, LOS_SWTMR_MODE_PERIOD, BoxbSwtHandlerB, &idB, (UINTPTR)100);
        r3 = LOS_SwtmrStart(idA);
        r4 = LOS_SwtmrStart(idB);
        if ((r1 != LOS_OK) || (r2 != LOS_OK) || (r3 != LOS_OK) || (r4 != LOS_OK)) {
            PRINTK("boxB swtmr create/start FAIL %x %x %x %x\n", r1, r2, r3, r4);
        }
    }
#endif
    for (i = 0; i < 5; i++) {
        LOS_PrintStr("Hello boxB!\n");
        LOS_TaskDelay(300);
    }
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    /* 1500 ticks of print loop at a 200-tick interval: ~7 firings each */
    if ((g_boxbSwtA >= 2U) && (g_boxbSwtBn >= 2U) && (g_boxbSwtB == (g_boxbSwtBn * 100U))) {
        LOS_PrintStr("boxB swtmr test OK\n");
    } else {
        LOS_PrintStr("boxB swtmr test FAIL\n");
    }
#endif
}

VOID boxBChurnEntry(VOID)
{
    /* Churn regression: one print + one delay, then return. The exit path must
     * return BOTH the pool TCB and the pool kernel-stack node, or the next
     * re-create fails. */
    LOS_PrintStr("boxB churn cycle\n");
    LOS_TaskDelay(200);
}
