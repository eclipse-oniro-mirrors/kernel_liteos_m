/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * los/race_dtfuzz.c - multi-task races on three targets that the earlier fuzz did not reach.
 *
 * Shape: a helper task pends on a resource with timeout T; the main task posts or writes after a delay D.
 * The byte stream drives the (T, D) combinations across the wake-up versus timeout-expiry race window:
 *   sem_race:   LOS_SemPend woken up versus timing out
 *   mux_race:   LOS_MuxPend ownership transfer (including the priority-inheritance path)
 *   queue_race: LOS_QueueReadCopy blocking read woken up, plus data integrity
 *
 * Contract (+/-1 tick absorbs scheduling jitter; asserted only when |D-T| >= 2):
 *   D+1 < T  -> the helper must be woken (the post/write precedes the timeout)
 *   D > T+1  -> the helper must time out (the timeout precedes the post/write)
 *   a helper that never returns -> contract violated, rc=10
 *
 * Resource discipline: the helper deletes itself (the engine's yield reclaims its stack); the main task
 * deletes the resource in the same exec. About 3-6 ticks per exec; the downshift budget is 150 execs per 10 s.
 */

#include "dtfuzz.h"
#include "osTest.h"
#include "los_task.h"
#include "los_sem.h"
#include "los_mux.h"
#include "los_queue.h"
#include <string.h>

typedef struct {
    volatile UINT32 done;
    volatile UINT32 ret;
    volatile UINT32 data0;
    UINT32 handle;
    UINT32 timeout;
    UINT32 pattern;
} RaceCtx;

static RaceCtx g_race;
static UINT8 g_raceBuf[4];

static VOID RaceParamInit(TSK_INIT_PARAM_S *p, CHAR *name, TSK_ENTRY_FUNC entry)
{
    (VOID)memset(p, 0, sizeof(*p));
    p->pcName = name;
    p->pfnTaskEntry = entry;
    p->uwStackSize = 0x400;
    p->usTaskPrio = 25; /* lower than the test task: runs while the main task delays */
}

static UINT32 RaceWaitDone(UINT32 bound)
{
    UINT32 wait = 0;
    while ((g_race.done == 0) && (wait < bound)) {
        LOS_TaskDelay(1);
        wait++;
    }
    return g_race.done;
}

static VOID SemRaceHelper(UINT32 arg)
{
    (VOID)arg;
    g_race.ret = LOS_SemPend(g_race.handle, g_race.timeout);
    g_race.done = 1;
    (VOID)LOS_TaskDelete(LOS_CurTaskIDGet());
}

static int SemRaceOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 t = 1 + (data[0] % 5); /* helper timeout 1..5 ticks */
    UINT32 d = data[1] % 4;       /* main task posts after 0..3 ticks */
    UINT32 sem = 0;
    if (LOS_SemCreate(0, &sem) != LOS_OK) { return 0; }
    g_race.done = 0; g_race.ret = 0;
    g_race.handle = sem; g_race.timeout = t;
    UINT32 tid = 0;
    TSK_INIT_PARAM_S p;
    RaceParamInit(&p, "FzSR", (TSK_ENTRY_FUNC)SemRaceHelper);
    if (LOS_TaskCreate(&tid, &p) != LOS_OK) {
        (VOID)LOS_SemDelete(sem);
        return 0;
    }
    LOS_TaskDelay(d);
    (VOID)LOS_SemPost(sem);
    UINT32 done = RaceWaitDone(t + d + 5);
    UINT32 ret = g_race.ret;
    (VOID)LOS_SemDelete(sem);
    if (done == 0) { return 10; }
    if ((d + 1 < t) && (ret != LOS_OK)) { return 11; }
    if ((d > t + 1) && (ret == LOS_OK)) { return 12; }
    return 0;
}
static const UINT8 kSemRaceSeed[] = { 0x03, 0x01, 0x00, 0x00 };
static const DtfuzzTarget kSemRace = {
    "sem_race", SemRaceOneInput, kSemRaceSeed, sizeof(kSemRaceSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosSemRace, "ItDtfuzzLosSemRace", kSemRace, TEST_LOS, TEST_FN_KERNEL_SEM)

static VOID MuxRaceHelper(UINT32 arg)
{
    (VOID)arg;
    g_race.ret = LOS_MuxPend(g_race.handle, g_race.timeout);
    if (g_race.ret == LOS_OK) {
        (VOID)LOS_MuxPost(g_race.handle);
    }
    g_race.done = 1;
    (VOID)LOS_TaskDelete(LOS_CurTaskIDGet());
}

static int MuxRaceOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 t = 1 + (data[0] % 5);
    UINT32 d = data[1] % 4;
    UINT32 mux = 0;
    if (LOS_MuxCreate(&mux) != LOS_OK) { return 0; }
    if (LOS_MuxPend(mux, 0) != LOS_OK) { /* the main task takes it first */
        (VOID)LOS_MuxDelete(mux);
        return 0;
    }
    g_race.done = 0; g_race.ret = 0;
    g_race.handle = mux; g_race.timeout = t;
    UINT32 tid = 0;
    TSK_INIT_PARAM_S p;
    RaceParamInit(&p, "FzMR", (TSK_ENTRY_FUNC)MuxRaceHelper);
    if (LOS_TaskCreate(&tid, &p) != LOS_OK) {
        (VOID)LOS_MuxPost(mux);
        (VOID)LOS_MuxDelete(mux);
        return 0;
    }
    LOS_TaskDelay(d);
    (VOID)LOS_MuxPost(mux); /* release: the helper may acquire it at once through ownership transfer */
    UINT32 done = RaceWaitDone(t + d + 5);
    UINT32 ret = g_race.ret;
    (VOID)LOS_MuxDelete(mux);
    if (done == 0) { return 10; }
    if ((d + 1 < t) && (ret != LOS_OK)) { return 11; }
    if ((d > t + 1) && (ret == LOS_OK)) { return 12; }
    return 0;
}
static const UINT8 kMuxRaceSeed[] = { 0x03, 0x01, 0x00, 0x00 };
static const DtfuzzTarget kMuxRace = {
    "mux_race", MuxRaceOneInput, kMuxRaceSeed, sizeof(kMuxRaceSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosMuxRace, "ItDtfuzzLosMuxRace", kMuxRace, TEST_LOS, TEST_FN_KERNEL_MUTEX)

static VOID QueueRaceHelper(UINT32 arg)
{
    (VOID)arg;
    UINT32 rlen = sizeof(g_raceBuf);
    g_race.ret = LOS_QueueReadCopy(g_race.handle, g_raceBuf, &rlen, g_race.timeout);
    g_race.data0 = g_raceBuf[0];
    g_race.done = 1;
    (VOID)LOS_TaskDelete(LOS_CurTaskIDGet());
}

static int QueueRaceOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 t = 1 + (data[0] % 5);
    UINT32 d = data[1] % 4;
    UINT32 qid = 0;
    if (LOS_QueueCreate("FzQR", 2, &qid, 0, 4) != LOS_OK) { return 0; }
    g_race.done = 0; g_race.ret = 0; g_race.data0 = 0;
    g_race.handle = qid; g_race.timeout = t;
    g_race.pattern = data[2];
    (VOID)memset(g_raceBuf, 0, sizeof(g_raceBuf));
    UINT32 tid = 0;
    TSK_INIT_PARAM_S p;
    RaceParamInit(&p, "FzQR", (TSK_ENTRY_FUNC)QueueRaceHelper);
    if (LOS_TaskCreate(&tid, &p) != LOS_OK) {
        (VOID)LOS_QueueDelete(qid);
        return 0;
    }
    LOS_TaskDelay(d);
    UINT8 msg[4];
    (VOID)memset(msg, (int)g_race.pattern, sizeof(msg));
    (VOID)LOS_QueueWriteCopy(qid, msg, sizeof(msg), 0);
    UINT32 done = RaceWaitDone(t + d + 5);
    UINT32 ret = g_race.ret;
    UINT32 data0 = g_race.data0;
    (VOID)LOS_QueueDelete(qid);
    if (done == 0) { return 10; }
    if (d + 1 < t) {
        if (ret != LOS_OK) { return 11; }
        if (data0 != g_race.pattern) { return 13; } /* data corrupted on the wake-up path */
    }
    if ((d > t + 1) && (ret == LOS_OK)) { return 12; }
    return 0;
}
static const UINT8 kQueueRaceSeed[] = { 0x03, 0x01, 0x5A, 0x00 };
static const DtfuzzTarget kQueueRace = {
    "queue_race", QueueRaceOneInput, kQueueRaceSeed, sizeof(kQueueRaceSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosQueueRace, "ItDtfuzzLosQueueRace", kQueueRace, TEST_LOS, TEST_FN_KERNEL_MSGQUEUE)

VOID ItSuiteDtfuzzLosRace(VOID)
{
    ItDtfuzzLosSemRace();
    ItDtfuzzLosMuxRace();
    ItDtfuzzLosQueueRace();
}
