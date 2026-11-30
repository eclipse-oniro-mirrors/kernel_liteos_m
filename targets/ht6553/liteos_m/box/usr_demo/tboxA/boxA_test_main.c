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

/* boxA_test_main.c - UTS usr-phase box entry (test builds only).
 *
 * Parks on g_utsPhase until the coordinator sets GO, runs the usr suites via the
 * SHARED iCunit copy (ICunitInit is NOT called), then publishes DONE and parks.
 * File name carries "boxA" so boxes.ld routes *boxA*.o into the boxA slots.
 */

#include "boxes_conf.h"
#include "los_task.h"
#include "syscalls.h"
#include "uts_phase.h"
#include "osTest.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"   /* BoxSwtmrInit */
#endif

extern VOID ItSuiteLosBoxUsr(VOID);

VOID boxTestEntry(VOID)
{
    /* Re-initialize the box heap from USER context: the pool lock must be created
     * HERE so OsMuxCreate draws the CB/sId from boxA's own pools. Skipping this
     * was the PC=0x414 crash. */
    UINT32 memRet = LOS_MemInit((VOID *)OS_BOXA_POOL_ADDR, (UINT32)BOXA_HEAP_SIZE);
    if (memRet != LOS_OK) {
        LOS_PrintStr("UTS: boxA heap LOS_MemInit failed!\n");
        return;
    }

    /* Wait for our turn: unbounded poll with the usr delay syscall (one tick
     * granularity). A token, not just g_utsPhase == GO, because boxB runs too
     * and both share ONE iCunit case slot and the pass/fail counters - the
     * token keeps them strictly sequential (boxA first, then hands over). */
    while (g_utsPhase != UTS_PHASE_GO) {
        LOS_TaskDelay(1);
    }

#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    /* Bring up this box's swtmr task AFTER the park, so the prio-0 consumer is
     * not scheduled during the kernel phase. Without it the box swtmr handlers
     * never fire and every "wait for the handler" phase times out. */
    {
        UINT32 swtRet = BoxSwtmrInit(LOS_BOXA_ID, 1024);
        if (swtRet != LOS_OK) {
            dprintf("UTS: BoxSwtmrInit failed, ret 0x%x\n", swtRet);
        }
    }
#endif

    PRINTK("\t\n --- UTS usr phase (boxA, user mode) --- \n\n");
    ItSuiteLosBoxUsr();
    PRINTK("--- UTS usr phase done ---\n");

    /* Mark done by writing OUR OWN slot: no lock needed/possible - SCHEDULER_LOCK
     * is ArchIntLock (kernel flash, faults from user). One aligned store is atomic. */
    g_utsDoneByWorld[1] = 1U;
#if (UTS_CONCURRENT_MODE == 0)
    /* Sequential mode: hand the baton to boxB (written after the done flag). */
    g_utsTurnB = 1U;
#endif
    PRINTK("UTS: boxA suite done (%u of %u)\n", 1U, g_utsBoxCount);

    /* Park: the entry task remains as the box anchor. */
    while (1) {
        LOS_TaskDelay(0xFFFF);
    }
}
