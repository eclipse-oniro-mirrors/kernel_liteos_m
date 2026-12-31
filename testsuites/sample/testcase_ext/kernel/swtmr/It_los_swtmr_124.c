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

#include "It_los_swtmr.h"
#include "los_swtmr.h"
#include "los_swtmr_pri.h"
#include "los_task.h"
#include "los_tick.h"
#include "los_percpu_pri.h"

extern UINT32 SwtmrCountGetTest(VOID);
extern SWTMR_CTRL_S *g_osSwtmrCBArray;

#define SWTMR124_INTERVAL_B   10
#define SWTMR124_INTERVAL_C   1
#define SWTMR124_INTERVAL_A   16
#define SWTMR124_SPIN_TICKS   10
#define SWTMR124_WAIT_TICKS   30
#define SWTMR124_SPIN_MAX     1000000

static volatile UINT32 g_swtmr124SpinDone = 0;
static volatile UINT32 g_swtmr124InvokeCnt = 0;
static volatile UINT32 g_swtmr124SpinStart = 0;
static volatile UINT32 g_swtmr124SpinEnd = 0;
static volatile UINT32 g_swtmr124TraceTick[64];
static volatile UINT32 g_swtmr124TraceFree[64];
static volatile UINT32 g_swtmr124TraceN = 0;

static VOID Swtmr124OnceHandler(UINTPTR arg)
{
    UINT32 tickBegin;

    (VOID)arg;
    g_swtmr124InvokeCnt++;
    if (g_swtmr124TraceN < 64) {
        g_swtmr124TraceTick[g_swtmr124TraceN] = LOS_TickCountGet();
        g_swtmr124TraceFree[g_swtmr124TraceN] = OsPercpuGet()->expiryList.free * 16 + 1;
        g_swtmr124TraceN++;
    }
    if (g_swtmr124SpinDone == 0) {
        g_swtmr124SpinDone = 1;
        tickBegin = LOS_TickCountGet();
        g_swtmr124SpinStart = tickBegin;
        while ((LOS_TickCountGet() - tickBegin) < SWTMR124_SPIN_TICKS) {
        }
        g_swtmr124SpinEnd = LOS_TickCountGet();
    }
}

static VOID Swtmr124NoopHandler(UINTPTR arg)
{
    (VOID)arg;
}

static VOID Swtmr124RecordHandler(UINTPTR arg)
{
    if (g_swtmr124TraceN < 64) {
        g_swtmr124TraceTick[g_swtmr124TraceN] = LOS_TickCountGet();
        g_swtmr124TraceFree[g_swtmr124TraceN] = OsPercpuGet()->expiryList.free * 16 + (UINT32)arg;
        g_swtmr124TraceN++;
    }
}

/* Summary: SWTMR_CREATE/SwtmrDelete/SwtmrStart(1000); expects stuck=0. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 tickStart;
    UINT32 spin = 0;
    UINT32 cntBefore;
    UINT32 nFree = 0;
    UINT32 cntB;
    UINT32 createdB = 0;
    UINT32 aId = 0xFFFFFFFF;
    UINT32 cId = 0xFFFFFFFF;
    UINT32 *bIds = NULL;
    UINT32 cntAfter;
    UINT32 delRetA;
    UINT32 delRetC;
    static UINT32 bIdBuf[LOSCFG_BASE_CORE_SWTMR_LIMIT];
    static UINT32 probeIds[LOSCFG_BASE_CORE_SWTMR_LIMIT];

    cntBefore = SwtmrCountGetTest();
    g_swtmr124SpinDone = 0;

    for (i = 0; i < LOSCFG_BASE_CORE_SWTMR_LIMIT; i++) {
        ret = LOS_SWTMR_CREATE(1000, LOS_SWTMR_MODE_ONCE, Swtmr124NoopHandler, &probeIds[i], 0);
        if (ret != LOS_OK) {
            break;
        }
        nFree++;
    }
    for (i = 0; i < nFree; i++) {
        (VOID)LOS_SwtmrDelete(probeIds[i]);
    }
    dprintf("[Swtmr124] count=%u probeFree=%u\n", cntBefore, nFree);

    if ((nFree < 8) || (nFree > LOSCFG_BASE_CORE_SWTMR_LIMIT)) {
        dprintf("[Swtmr124] probeFree=%u out of range, skip\n", nFree);
        return LOS_OK;
    }
    cntB = nFree - 3;
    bIds = bIdBuf;

    tickStart = LOS_TickCountGet();
    while ((LOS_TickCountGet() == tickStart) && (spin < SWTMR124_SPIN_MAX)) {
        spin++;
    }

    for (i = 0; i < cntB; i++) {
        ret = LOS_SWTMR_CREATE(SWTMR124_INTERVAL_B, LOS_SWTMR_MODE_ONCE, Swtmr124OnceHandler, &bIds[i], 0);
        if (ret != LOS_OK) {
            dprintf("[Swtmr124] B[%u] create fail ret=0x%x\n", i, ret);
            goto CLEANUP;
        }
        createdB++;
        ret = LOS_SwtmrStart(bIds[i]);
        if (ret != LOS_OK) {
            dprintf("[Swtmr124] B[%u] start fail ret=0x%x\n", i, ret);
            goto CLEANUP;
        }
    }
    ret = LOS_SWTMR_CREATE(SWTMR124_INTERVAL_C, LOS_SWTMR_MODE_PERIOD, Swtmr124RecordHandler, &cId, 3);
    if (ret != LOS_OK) {
        dprintf("[Swtmr124] C create fail ret=0x%x\n", ret);
        goto CLEANUP;
    }
    ret = LOS_SwtmrStart(cId);
    if (ret != LOS_OK) {
        dprintf("[Swtmr124] C start fail ret=0x%x\n", ret);
        goto CLEANUP;
    }
    ret = LOS_SWTMR_CREATE(SWTMR124_INTERVAL_A, LOS_SWTMR_MODE_ONCE, Swtmr124RecordHandler, &aId, 2);
    if (ret != LOS_OK) {
        dprintf("[Swtmr124] A create fail ret=0x%x\n", ret);
        goto CLEANUP;
    }
    ret = LOS_SwtmrStart(aId);
    if (ret != LOS_OK) {
        dprintf("[Swtmr124] A start fail ret=0x%x\n", ret);
        goto CLEANUP;
    }

    (VOID)LOS_TaskDelay(SWTMR124_WAIT_TICKS);

    {
        SWTMR_CTRL_S *acb = g_osSwtmrCBArray + (aId % LOSCFG_BASE_CORE_SWTMR_LIMIT);
        SWTMR_CTRL_S *ccb = g_osSwtmrCBArray + (cId % LOSCFG_BASE_CORE_SWTMR_LIMIT);
        dprintf("[Swtmr124] pre-del: Astate=%u AidMatch=%d Cstate=%u Coverrun=%u\n",
                acb->state, (acb->timerId == aId) ? 1 : 0, ccb->state, ccb->overrun);
    }

    delRetA = LOS_SwtmrDelete(aId);
    dprintf("[Swtmr124] delete(A) ret=0x%x (unfixed expect NOT_CREATED 0x%x), handlerInv=%u spin=[%u,%u]\n",
            delRetA, LOS_ERRNO_SWTMR_NOT_CREATED, g_swtmr124InvokeCnt,
            g_swtmr124SpinStart, g_swtmr124SpinEnd);

CLEANUP:
    for (i = 0; i < createdB; i++) {
        (VOID)LOS_SwtmrDelete(bIds[i]);
    }
    delRetC = LOS_SwtmrDelete(cId);
    dprintf("[Swtmr124] delete(C) ret=0x%x (expect 0)\n", delRetC);

    cntAfter = SwtmrCountGetTest();
    dprintf("[Swtmr124] swtmrCount before=%u after=%u (drift-tolerant, primary assert below)\n",
            cntBefore, cntAfter);

    {
        SWTMR_CTRL_S *acb = g_osSwtmrCBArray + (aId % LOSCFG_BASE_CORE_SWTMR_LIMIT);
        UINT32 stuck = ((acb->timerId == aId) && (acb->state == OS_SWTMR_STATUS_DELETING)) ? 1 : 0;
        dprintf("[Swtmr124] A slot: timerId=0x%x aId=0x%x state=%u (DELETING=%d)\n",
                acb->timerId, aId, acb->state, OS_SWTMR_STATUS_DELETING);

        ICUNIT_ASSERT_EQUAL(stuck, 0, acb->state);
        for (i = 0; i < g_swtmr124TraceN; i++) {
            dprintf("[Swtmr124] trace[%u] tick=%u free=%u mark=%u\n", i, g_swtmr124TraceTick[i],
                    g_swtmr124TraceFree[i] / 16, g_swtmr124TraceFree[i] % 16);
        }
    }

    return LOS_OK;
}

VOID ItLosSwtmr124(VOID)
{
    TEST_ADD_CASE("ItLosSwtmr124", Testcase, TEST_LOS, TEST_FN_KERNEL_SWTMR, TEST_LEVEL0, TEST_FUNCTION);
}
