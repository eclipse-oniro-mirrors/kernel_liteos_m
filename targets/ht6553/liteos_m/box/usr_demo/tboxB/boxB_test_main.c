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
 *
 * boxA's heap is shared by ~30 cases, so boxB (no other consumer) exists to test
 * the destructive heap lifecycle (LOS_MemDeInit / LOS_MemInit).
 *   FLASH 64K @0x08030000; RAM 16K @0x2004C000: .bss ~4.1K, heap ~12.2K.
 * File name carries "boxB" so boxes.ld routes *boxB*.o into the boxB slots.
 */

#include "boxes_conf.h"
/* los_task.h is required: boxes_res_conf.h declares the box CB tables by type,
 * and the LosEventCB/LosMuxCB/... typedefs arrive through this chain. */
#include "los_task.h"
#include "los_memory.h"
#include "los_debug.h"
#include "syscalls.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"
#endif

#include "uts_phase.h"

extern VOID ItSuiteLosBoxBUsr(VOID);

VOID boxBTestEntry(VOID)
{
    /* Build this box's heap from USER context: the pool lock must be created HERE
     * so OsMuxCreate draws the CB/sId from boxB's own pools. boxB has MUX_LIMIT=1
     * and SID_LIMIT=1, so this call exhausts both - the suite is heap-only. */
    UINT32 ret = LOS_MemInit((VOID *)OS_BOXB_POOL_ADDR, (UINT32)BOXB_HEAP_SIZE);
    if (ret != LOS_OK) {
        LOS_PrintStr("UTS: boxB heap LOS_MemInit failed!\n");
        /* Do NOT return: the coordinator waits on the run token; hand it back and park. */
        g_utsDoneByWorld[2] = 1U;   /* ours alone; no lock (see below) */
        while (1) {
            LOS_TaskDelay(0xFFFF);
        }
    }

    /* Wait for our turn (unbounded poll): boxA passes the baton, keeping suites sequential. */
#if (UTS_CONCURRENT_MODE == 1)
    /* Concurrent: the kernel sets GO once, every box starts together. */
    while (g_utsPhase != UTS_PHASE_GO) {
        LOS_TaskDelay(1);
    }
#else
    /* Sequential: wait for GO and for boxA to finish, so suites never overlap. */
    while ((g_utsPhase != UTS_PHASE_GO) || (g_utsTurnB == 0U)) {
        LOS_TaskDelay(1);
    }
#endif

#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    /* Bring up this box's timer task (boxB's second TCB) before the test phase so
     * the measured heap includes its static stack. Do NOT remove: TASK_LIMIT=2. */
    ret = BoxSwtmrInit(LOS_BOXB_ID, 1024);
    if (ret != LOS_OK) {
        PRINTK("UTS: boxB BoxSwtmrInit failed 0x%x\n", ret);
    }
#endif

    /* Banner is loud so a missing one means boxB never ran (shared iCunit counters). */
    PRINTK("\n================ UTS usr phase (boxB, user mode) ================\n");
    dprintf("[BOXB] entering boxB suite: heap=0x%x size=%u\n",
            (UINT32)OS_BOXB_POOL_ADDR, (UINT32)BOXB_HEAP_SIZE);
    ItSuiteLosBoxBUsr();
    dprintf("[BOXB] boxB suite finished\n");
    PRINTK("================ UTS usr phase (boxB) done ================\n");

    /* Mark done: own slot, no lock - SCHEDULER_LOCK is ArchIntLock (kernel flash,
     * faults from user) and boxB has no mux left. One aligned store is atomic. */
    g_utsDoneByWorld[2] = 1U;
    PRINTK("UTS: boxB suite done (%u of %u)\n", 1U, g_utsBoxCount);

    /* Park: returning would delete the box's only guaranteed TCB. */
    while (1) {
        LOS_TaskDelay(0xFFFF);
    }
}
