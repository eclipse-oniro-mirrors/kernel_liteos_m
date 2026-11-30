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


/* boxB_test_main.c - boxB UTS usr-phase entry (test builds only).
 * boxA's heap is shared by many cases, so boxB (otherwise idle) runs the
 * destructive heap lifecycle test (LOS_MemDeInit / LOS_MemInit).
 *   FLASH 64K @0x08030000, RAM 16K @0x2001C000 (heap ~12.2K).
 * File name carries "boxB": boxes.ld routes *boxB*.o into the boxB slots. */

#include "boxes_conf.h"
/* los_task.h is required: it provides the LosEventCB / LosMuxCB / LosSemCB /
 * LosQueueCB typedefs used by the externs in boxes_res_conf.h. */
#include "los_task.h"
#include "los_memory.h"
#include "los_debug.h"
#include "syscalls.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"
#endif

#include "uts_phase.h"
#include "uts_box_fault.h"

extern VOID ItSuiteLosBoxBUsr(VOID);

VOID boxBTestEntry(VOID)
{
    /* Build this box's heap from USER context: the pool lock's mux must be
     * created here so its CB and sId come from boxB's own pools.
     * boxB has MUX_LIMIT = 1 and SID_LIMIT = 1, so this single call consumes
     * both pools; nothing else here may create an IPC object. */
    UINT32 ret = LOS_MemInit((VOID *)OS_BOXB_POOL_ADDR, (UINT32)BOXB_HEAP_SIZE);
    if (ret != LOS_OK) {
        LOS_PrintStr("UTS: boxB heap LOS_MemInit failed!\n");
        /* Do NOT return: hand the baton back and park, or the coordinator
         * times out. */
        g_utsDoneByWorld[2] = 1U;   /* ours alone; no lock (see below) */
        while (1) {
            LOS_TaskDelay(0xFFFF);
        }
    }

    /* Wait for our turn; boxA runs first and passes the baton here. */
#if (UTS_CONCURRENT_MODE == 1) || defined(LOSCFG_TEST_BOX_FAULT)
    /* Concurrent mode: the kernel sets GO once and every box starts together. */
    while (g_utsPhase != UTS_PHASE_GO) {
        LOS_TaskDelay(1);
    }
#else
    /* Sequential control: also wait for boxA to finish, so the suites never
     * overlap. */
    while ((g_utsPhase != UTS_PHASE_GO) || (g_utsTurnB == 0U)) {
        LOS_TaskDelay(1);
    }
#endif

#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    /* Bring up this box's timer task, before the test phase so the measured
     * heap already includes its static stack. Do not remove it to "free a
     * slot": it proves the box's pool wiring. */
    ret = BoxSwtmrInit(LOS_BOXB_ID, 1024);
    if (ret != LOS_OK) {
        PRINTK("UTS: boxB BoxSwtmrInit failed 0x%x\n", ret);
    }
#endif

    /* Banner is loud on purpose: a missing banner means boxB never ran. */
    PRINTK("\n================ UTS usr phase (boxB, user mode) ================\n");
    dprintf("[BOXB] entering boxB suite: heap=0x%x size=%u\n",
            (UINT32)OS_BOXB_POOL_ADDR, (UINT32)BOXB_HEAP_SIZE);
#ifdef LOSCFG_TEST_BOX_FAULT
#if (UTS_FAULT_BOX == 0)
    /* boxA fails first: start once the kernel confirms its destruction. */
    while (g_utsProbeDestroyed == 0U) {
        LOS_TaskDelay(1);
    }
    dprintf("[BOXB] scheduled after boxA destruction\n");
#endif
#endif
    ItSuiteLosBoxBUsr();
#ifdef LOSCFG_TEST_BOX_FAULT
#if (UTS_FAULT_BOX == 1)
    /* Appended after the regular cases: all must run and be counted first. */
#if (UTS_FAULT_MIDCASE == 1)
    /* Let boxA get well into its own suite, then preempt it. */
    while (ICunitGetWorldPass(UTS_SURVIVOR_BOX + 1U) < UTS_FAULT_MIDCASE_CASES) {
        LOS_TaskDelay(1);
    }
#endif
    dprintf("[BOXB] raising fault kind=%u: entry=0x%x data=0x%x\n", (UINT32)LOSCFG_TEST_BOX_FAULT_KIND,
            (UINT32)(UINTPTR)boxAEntry, (UINT32)OS_BOXA_POOL_ADDR);
    UtsRaiseBoxFault((UINTPTR)boxAEntry, OS_BOXA_POOL_ADDR, (UINTPTR)LOS_Printf & ~(UINTPTR)1U);
    dprintf("[BOXB] FAULT RETURNED: the access was not blocked\n");
#endif
#endif
    dprintf("[BOXB] boxB suite finished\n");
    PRINTK("================ UTS usr phase (boxB) done ================\n");

    /* End of the chain: the coordinator may print the unified report now.
     * Same as boxA: own slot, no lock (SCHEDULER_LOCK = ArchIntLock lives in
     * kernel flash); one writer + one aligned store is atomic here. */
    g_utsDoneByWorld[2] = 1U;
    PRINTK("UTS: boxB suite done (%u of %u)\n", 1U, g_utsBoxCount);

    /* Park: the entry task stays as the box anchor (boxB has no spare TCB). */
    while (1) {
        LOS_TaskDelay(0xFFFF);
    }
}
