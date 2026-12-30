/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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
#include "los_resleak_test.h"
#include "los_mux.h"
#include "los_mux_pri.h"
#include "los_sem.h"
#include "los_sem_pri.h"
#include "los_queue.h"
#include "los_swtmr.h"
#include "los_task_pri.h"
#include "los_task.h"
#include "los_memory_pri.h"
#include "los_config.h"
#ifdef LOSCFG_KERNEL_SIGNAL
#include "los_signal.h"
#include <signal.h>
#endif
#include <time.h>
#include <stdio.h>
#ifdef LOSCFG_POSIX_MQUEUE_API
#include <mqueue.h>
#include <fcntl.h>
#endif

#ifdef LOSCFG_SHELL
extern UINT32 OsShellInit(VOID);
#endif

extern UINT32 QueueUsedCountGet(VOID);
extern UINT32 TaskUsedCountGet(VOID);
extern UINT32 SwtmrCountGetTest(VOID);

STATIC ResLeakStat g_resLeakBeforeStat;
STATIC volatile UINT32 g_resLeakTotalCnt = 0;

STATIC UINT32 OsResLeakMemUsedGet(VOID)
{
#if defined(LOSCFG_KERNEL_MEM_TLSF) && defined(LOSCFG_MEM_WATERLINE)
    return ((struct OsMemPoolHead *)m_aucSysMem0)->info.curUsedSize;
#else
    return LOS_MemTotalUsedGet(m_aucSysMem0);
#endif
}

#if defined(LOSCFG_KERNEL_MEM_TLSF) && defined(LOSCFG_MEM_WATERLINE)
#define RESLEAK_PEAK_PROBE 1
#elif defined(LOSCFG_KERNEL_MEM_BESTFIT) || defined(LOSCFG_KERNEL_MEM_BESTFIT_LITTLE)
#define RESLEAK_PEAK_PROBE 2
#endif

#if RESLEAK_PEAK_PROBE == 1
STATIC UINT32 g_resLeakPeakSaved;

STATIC UINT32 OsMemPeakRead(VOID)
{
    struct OsMemPoolHead *pool = (struct OsMemPoolHead *)m_aucSysMem0;
    return pool->info.waterLine;
}

STATIC VOID OsMemPeakWrite(UINT32 size)
{
    struct OsMemPoolHead *pool = (struct OsMemPoolHead *)m_aucSysMem0;
    pool->info.waterLine = size;
}

STATIC UINT32 OsMemUsedSizeRead(VOID)
{
    struct OsMemPoolHead *pool = (struct OsMemPoolHead *)m_aucSysMem0;
    return pool->info.curUsedSize;
}

STATIC VOID OsMemPeakProbeBegin(VOID)
{
    g_resLeakPeakSaved = OsMemPeakRead();
    OsMemPeakWrite(OsMemUsedSizeRead());
}

STATIC UINT32 OsMemPeakProbeEnd(VOID)
{
    UINT32 casePeak = OsMemPeakRead();
    OsMemPeakWrite((casePeak > g_resLeakPeakSaved) ? casePeak : g_resLeakPeakSaved);
    return casePeak;
}
#endif

#if RESLEAK_PEAK_PROBE == 2
STATIC volatile UINT32 g_resLeakPeakArmed = 0;
STATIC UINT32 g_resLeakCasePeak = 0;

STATIC VOID OsResLeakAllocHook(VOID)
{
    UINT32 used;
    if (g_resLeakPeakArmed == 0) {
        return;
    }
    used = LOS_MemTotalUsedGet(m_aucSysMem0);
    if (used > g_resLeakCasePeak) {
        g_resLeakCasePeak = used;
    }
}

STATIC VOID OsMemPeakProbeBegin(VOID)
{
    g_resLeakCasePeak = LOS_MemTotalUsedGet(m_aucSysMem0);
    g_resLeakPeakArmed = 1;
    g_MALLOC_HOOK = OsResLeakAllocHook;
}

STATIC UINT32 OsMemPeakProbeEnd(VOID)
{
    UINT32 used;
    g_resLeakPeakArmed = 0;
    used = LOS_MemTotalUsedGet(m_aucSysMem0);
    return (used > g_resLeakCasePeak) ? used : g_resLeakCasePeak;
}
#endif

STATIC VOID OsResLeakForceReclaim(VOID)
{
    /* Intentionally empty: calling LOS_TaskResRecycle() here (as main did)
     * forcibly reclaims task resources mid-test, corrupting TCB/stack state
     * for tests that create and exit tasks - causes TSK_TCB_UNAVAILABLE and
     * TSK_DELAY_IN_LOCK regressions on the emulated-arm mini-system demo. Resource
     * reclamation is left to the idle task and LOS_TaskCreate as designed. */
}

#ifdef LOSCFG_POSIX_MQUEUE_API
STATIC VOID OsResLeakMqueuePreInit(VOID)
{
    STATIC UINT32 s_preInitialized = 0;
    mqd_t mqd;
    const CHAR *name = "/resleak_mq_prewarm";

    if (s_preInitialized != 0) {
        return;
    }
    s_preInitialized = 1;

    mqd = mq_open(name, O_CREAT | O_RDWR, 0, NULL);
    if (mqd != (mqd_t)-1) {
        (VOID)mq_close(mqd);
        (VOID)mq_unlink(name);
    }
}
#endif

STATIC VOID OsResLeakLazyLockPreInit(VOID)
{
    time_t now = 0;

#ifndef __aarch64__
    /* aarch64: localtime/tzset trigger the LibcLock lazy-init path
     * (first LOS_MuxCreate + Pend on this core) and corrupt the caller
     * stack canary. Root cause pending; the posix time suite is not
     * enabled on aarch64 anyway, so skip this prewarm there. */
    (VOID)localtime(&now);
    tzset();
#endif
    (VOID)now;
#ifdef LOSCFG_POSIX_FS_API
    (VOID)fflush(NULL);
#endif

#ifdef LOSCFG_KERNEL_SIGNAL
    (VOID)LOS_SignalSet(SIGHUP, SIG_DFL);
#endif

#ifdef LOSCFG_SHELL
    (VOID)OsShellInit();
#endif
}

VOID OsResLeakInit(VOID)
{
#ifdef LOSCFG_POSIX_MQUEUE_API
    OsResLeakMqueuePreInit();
#endif
    OsResLeakLazyLockPreInit();
    OsResLeakForceReclaim();
#if RESLEAK_PEAK_PROBE == 2
    g_MALLOC_HOOK = OsResLeakAllocHook;
#endif
}

UINT32 OsResLeakMuxCountGet(VOID)
{
    UINT32 intSave;
    UINT32 count = 0;
    UINT32 index;

    intSave = LOS_IntLock();
    for (index = 0; index < LOSCFG_BASE_IPC_MUX_LIMIT; index++) {
        LosMuxCB *muxNode = ((LosMuxCB *)g_osAllMux) + index;
        if (muxNode->muxStat == LOS_USED) {
            count++;
        }
    }
    (VOID)LOS_IntRestore(intSave);
    return count;
}

UINT32 OsResLeakSemCountGet(VOID)
{
    UINT32 intSave;
    UINT32 count = 0;
    UINT32 index;

    intSave = LOS_IntLock();
    for (index = 0; index < LOSCFG_BASE_IPC_SEM_LIMIT; index++) {
        LosSemCB *semNode = ((LosSemCB *)g_osAllSem) + index;
        if (semNode->semStat == LOS_USED) {
            count++;
        }
    }
    (VOID)LOS_IntRestore(intSave);
    return count;
}

STATIC VOID OsResLeakDrainPendingRecycle(VOID)
{
    extern LOS_DL_LIST g_taskRecycleList;

    if (LOS_ListEmpty(&g_taskRecycleList)) {
        return;
    }
    (VOID)LOS_TaskDelay(1);
}

VOID OsResLeakCheckBegin(VOID)
{
    OsResLeakDrainPendingRecycle();
    OsResLeakForceReclaim();
    g_resLeakBeforeStat.muxCnt = OsResLeakMuxCountGet();
    g_resLeakBeforeStat.queueCnt = QueueUsedCountGet();
    g_resLeakBeforeStat.semCnt = OsResLeakSemCountGet();
    g_resLeakBeforeStat.swtmrCnt = SwtmrCountGetTest();
    g_resLeakBeforeStat.taskCnt = TaskUsedCountGet();
    g_resLeakBeforeStat.memUsed = OsResLeakMemUsedGet();
#ifdef RESLEAK_PEAK_PROBE
    OsMemPeakProbeBegin();
#endif
}

VOID OsResLeakCheckEnd(const CHAR *caseName)
{
    ResLeakStat after;
    UINT32 leakCnt = 0;

    OsResLeakDrainPendingRecycle();
    OsResLeakForceReclaim();
    after.taskCnt = TaskUsedCountGet();
    after.memUsed = OsResLeakMemUsedGet();
    if ((after.memUsed != g_resLeakBeforeStat.memUsed) ||
        (after.taskCnt != g_resLeakBeforeStat.taskCnt)) {
        (VOID)LOS_TaskDelay(1);
        OsResLeakDrainPendingRecycle();
        after.taskCnt = TaskUsedCountGet();
        after.memUsed = OsResLeakMemUsedGet();
    }
    after.muxCnt = OsResLeakMuxCountGet();
    after.queueCnt = QueueUsedCountGet();
    after.semCnt = OsResLeakSemCountGet();
    after.swtmrCnt = SwtmrCountGetTest();

#ifdef RESLEAK_PEAK_PROBE
    UINT32 casePeak = OsMemPeakProbeEnd();
    if (casePeak > g_resLeakBeforeStat.memUsed) {
        dprintf("[MemPeak] %s: peak %u, entry %u, transient +%u\n", caseName,
            casePeak, g_resLeakBeforeStat.memUsed, casePeak - g_resLeakBeforeStat.memUsed);
    }
#endif

    if (after.muxCnt != g_resLeakBeforeStat.muxCnt) {
        dprintf("[ResLeak] %s: mux leak! before=%u after=%u\n",
                caseName, g_resLeakBeforeStat.muxCnt, after.muxCnt);
        leakCnt++;
    }
    if (after.queueCnt != g_resLeakBeforeStat.queueCnt) {
        dprintf("[ResLeak] %s: queue leak! before=%u after=%u\n",
                caseName, g_resLeakBeforeStat.queueCnt, after.queueCnt);
        leakCnt++;
    }
    if (after.semCnt != g_resLeakBeforeStat.semCnt) {
        dprintf("[ResLeak] %s: sem leak! before=%u after=%u\n",
                caseName, g_resLeakBeforeStat.semCnt, after.semCnt);
        leakCnt++;
    }
    if (after.swtmrCnt != g_resLeakBeforeStat.swtmrCnt) {
        dprintf("[ResLeak] %s: swtmr leak! before=%u after=%u\n",
                caseName, g_resLeakBeforeStat.swtmrCnt, after.swtmrCnt);
        leakCnt++;
    }
    if (after.taskCnt != g_resLeakBeforeStat.taskCnt) {
        dprintf("[ResLeak] %s: task leak! before=%u after=%u\n",
                caseName, g_resLeakBeforeStat.taskCnt, after.taskCnt);
        if (after.taskCnt > g_resLeakBeforeStat.taskCnt) {
            leakCnt++;
        }
    }
    if (after.memUsed != g_resLeakBeforeStat.memUsed) {
        dprintf("[ResLeak] %s: memory leak! before=%u after=%u\n",
                caseName, g_resLeakBeforeStat.memUsed, after.memUsed);
        if (after.memUsed > g_resLeakBeforeStat.memUsed) {
            leakCnt++;
        }
    }

    if (leakCnt > 0) {
        g_resLeakTotalCnt += leakCnt;
        dprintf("[ResLeak] %s: %u resource(s) leaked in this case\n", caseName, leakCnt);
    }
}

UINT32 OsResLeakGetTotalLeakCnt(VOID)
{
    return g_resLeakTotalCnt;
}

