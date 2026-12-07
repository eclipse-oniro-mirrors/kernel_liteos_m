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
 * Parks until the kernel phase sets GO, runs the usr suites through the shared
 * iCunit copy, then publishes DONE and parks as the box anchor.
 * File name carries "boxA": boxes.ld routes *boxA*.o into the boxA slots. */

#include "boxes_conf.h"
#include "los_task.h"
#include "syscalls.h"
#include "uts_phase.h"
#include "los_mux.h"
#include "los_sem.h"
#include "los_queue.h"
#include "los_event_sid.h"
#include "uts_box_fault.h"
#include "osTest.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"   /* BoxSwtmrInit */
#endif

extern VOID ItSuiteLosBoxUsr(VOID);

VOID boxTestEntry(VOID)
{
    /* Re-initialize the box heap from USER context: the pool lock's mux must be
     * created here so its CB and sId come from boxA's own pools. OsBoxEnvBuild
     * leaves the box heap untouched. */
    UINT32 memRet = LOS_MemInit((VOID *)OS_BOXA_POOL_ADDR, (UINT32)BOXA_HEAP_SIZE);
    if (memRet != LOS_OK) {
        LOS_PrintStr("UTS: boxA heap LOS_MemInit failed!\n");
        return;
    }

    /* Resources of THIS box for the cross-box delete case: boxB must not be
     * able to delete them. They are made here, in boxA's own context, because
     * a resource belongs to the box whose task created it. Released again
     * below, before our own cases start. */
    {
        UINT32 sid = 0;

        if (LOS_MuxCreate(&sid) == LOS_OK) {
            g_utsBoxAMuxSid = sid;
        }
        sid = 0;
        if (LOS_SemCreate(1U, &sid) == LOS_OK) {
            g_utsBoxASemSid = sid;
        }
        sid = 0;
        if (LOS_QueueCreate("utsAq", 2U, &sid, 0U, sizeof(UINT32)) == LOS_OK) {
            g_utsBoxAQueSid = sid;
        }
        sid = 0;
        if (LOS_EventCreate(&sid) == LOS_OK) {
            g_utsBoxAEvtSid = sid;
        }
    }

    /* Wait for our turn (delay granularity is one tick). The baton keeps boxA
     * and boxB strictly sequential, since they share one iCunit case slot and
     * the pass/fail counters. */
    while (g_utsPhase != UTS_PHASE_GO) {
        LOS_TaskDelay(1);
    }

#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    /* Bring up this box's swtmr task AFTER the park, so it is not scheduled
     * during the kernel phase; the usr swtmr cases get it for their window. */
    {
        UINT32 swtRet = BoxSwtmrInit(LOS_BOXA_ID, 1024);
        if (swtRet != LOS_OK) {
            dprintf("UTS: BoxSwtmrInit failed, ret 0x%x\n", swtRet);
        }
    }
#endif

    PRINTK("\t\n --- UTS usr phase (boxA, user mode) --- \n\n");
#ifdef LOSCFG_TEST_BOX_FAULT
#if (UTS_FAULT_BOX == 1) && (UTS_FAULT_MIDCASE == 0)
    /* boxB fails first: start once the kernel confirms its destruction. */
    while (g_utsProbeDestroyed == 0U) {
        LOS_TaskDelay(1);
    }
    dprintf("[BOXA] scheduled after boxB destruction\n");
#endif
#endif
    /* boxB has finished with our resources (it says so through the flag;
     * the wait is bounded so a boxB that never ran cannot hang boxA): give
     * the IPC pools back before our own cases run. A handle that is still 0
     * was never created and has nothing to release. */
    {
        UINT32 sid;
        UINT32 poll;

        for (poll = 0U; (poll < 1000U) && (g_utsBoxAResDone == 0U); poll++) {
            LOS_TaskDelay(1);
        }

        /* a delete that fails means the resource was destroyed from boxB */
        sid = g_utsBoxAMuxSid;
        if (sid != 0U) {
            if (LOS_MuxDelete(sid) != LOS_OK) {
                g_utsBoxAResLost++;
            }
            g_utsBoxAMuxSid = 0U;
        }
        sid = g_utsBoxASemSid;
        if (sid != 0U) {
            if (LOS_SemDelete(sid) != LOS_OK) {
                g_utsBoxAResLost++;
            }
            g_utsBoxASemSid = 0U;
        }
        sid = g_utsBoxAQueSid;
        if (sid != 0U) {
            if (LOS_QueueDelete(sid) != LOS_OK) {
                g_utsBoxAResLost++;
            }
            g_utsBoxAQueSid = 0U;
        }
        sid = g_utsBoxAEvtSid;
        if (sid != 0U) {
            if (LOS_EventDelete(sid) != LOS_OK) {
                g_utsBoxAResLost++;
            }
            g_utsBoxAEvtSid = 0U;
        }
    }
    ItSuiteLosBoxUsr();
    PRINTK("--- UTS usr phase done ---\n");
#ifdef LOSCFG_TEST_BOX_FAULT
#if (UTS_FAULT_BOX == 0)
    /* Appended after the regular cases: all must run and be counted first. */
    dprintf("[BOXA] raising fault kind=%u: entry=0x%x data=0x%x\n", (UINT32)LOSCFG_TEST_BOX_FAULT_KIND,
            (UINT32)(UINTPTR)boxBEntry, (UINT32)OS_BOXB_POOL_ADDR);
    UtsRaiseBoxFault((UINTPTR)boxBEntry, OS_BOXB_POOL_ADDR, (UINTPTR)LOS_Printf & ~(UINTPTR)1U);
    dprintf("[BOXA] FAULT RETURNED: the access was not blocked\n");
#endif
#endif

    /* Mark done by writing OUR OWN slot - no lock needed or possible:
     * SCHEDULER_LOCK expands to ArchIntLock (kernel flash), and one aligned
     * store with a single writer is atomic here. */
    g_utsDoneByWorld[1] = 1U;
#if (UTS_CONCURRENT_MODE == 0)
    /* Sequential mode: hand the baton to boxB, after the done flag. */
    g_utsTurnB = 1U;
#endif
    PRINTK("UTS: boxA suite done (%u of %u)\n", 1U, g_utsBoxCount);

    /* Park: the entry task remains as the box anchor. */
    while (1) {
        LOS_TaskDelay(0xFFFF);
    }
}
