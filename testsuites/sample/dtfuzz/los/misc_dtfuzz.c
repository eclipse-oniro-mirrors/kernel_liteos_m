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

#include "dtfuzz.h"
#include "osTest.h"
#include "los_atomic.h"
#include "los_hwi.h"
#include "los_interrupt.h"
#include "los_rwsem.h"
#include "los_tick.h"
#include "los_task.h"

static int AtomicFamilyOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    Atomic atom = {0};
    Atomic64 atom64 = {0};
    INT32 v = (INT32)DtfuzzRdU32(data, size, 0);
    switch (data[4] % 8) {
        case 0: LOS_AtomicSet(&atom, v); (VOID)LOS_AtomicRead(&atom); break;
        case 1: (VOID)LOS_AtomicXchg32bits(&atom, v); break;
        case 2: (VOID)LOS_AtomicCmpXchg32bits(&atom, v, (INT32)DtfuzzRdU32(data, size, 0)); break;
        case 3: LOS_AtomicInc(&atom); LOS_AtomicDec(&atom);
                (VOID)LOS_AtomicIncRet(&atom); (VOID)LOS_AtomicDecRet(&atom); break;
        case 4: (VOID)LOS_AtomicAdd(&atom, v); (VOID)LOS_AtomicSub(&atom, v); break;
        case 5: LOS_Atomic64Set(&atom64, (INT64)DtfuzzRdU32(data, size, 0));
                (VOID)LOS_Atomic64Read(&atom64); break;
        case 6: LOS_Atomic64Inc(&atom64); LOS_Atomic64Dec(&atom64);
                (VOID)LOS_Atomic64IncRet(&atom64); (VOID)LOS_Atomic64DecRet(&atom64); break;
        case 7: (VOID)LOS_Atomic64Add(&atom64, (INT64)v); (VOID)LOS_Atomic64Sub(&atom64, (INT64)v); break;
        default: break;
    }
    return 0;
}
static const UINT8 kAtomicSeed[] = { 0x01, 0, 0, 0, 0x00, 0, 0, 0 };
static const DtfuzzTarget kAtomic = {
    "atomic_family", AtomicFamilyOneInput, kAtomicSeed, sizeof(kAtomicSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosAtomic, "ItDtfuzzLosAtomic", kAtomic, TEST_LOS, TEST_FN_KERNEL_TASKMGMT)

static VOID FzHwiHandler(VOID *parm) { (VOID)parm; }
static int HwiCreateDeleteOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 irqNum = 200 + (DtfuzzRdU32(data, size, 0) % 50);
    if (LOS_HwiCreate(irqNum, 5, 0, (HWI_PROC_FUNC)FzHwiHandler, NULL) == LOS_OK) {
        (VOID)LOS_HwiDelete(irqNum, NULL);
    }
    return 0;
}
static const UINT8 kHwiSeed[] = { 0x0A, 0, 0, 0 };
static const DtfuzzTarget kHwi = {
    "hwi_create_delete", HwiCreateDeleteOneInput, kHwiSeed, sizeof(kHwiSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosHwi, "ItDtfuzzLosHwi", kHwi, TEST_LOS, TEST_FN_KERNEL_IRQ)

static int IntLockOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    UINTPTR intSave = LOS_IntLock();
    LOS_IntRestore(intSave);
    return 0;
}
static const UINT8 kIntLockSeed[] = { 0x00 };
static const DtfuzzTarget kIntLock = {
    "intlock_restore", IntLockOneInput, kIntLockSeed, sizeof(kIntLockSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosIntLock, "ItDtfuzzLosIntLock", kIntLock, TEST_LOS, TEST_FN_KERNEL_IRQ)

#ifdef LOSCFG_BASE_IPC_RWSEM
static int RwsemFamilyOneInput(const uint8_t *data, size_t size)
{
    if (size < 5) { return 0; }
    UINT32 h = 0;
    if (LOS_RwsemCreate(&h) == LOS_OK) {
        (VOID)LOS_RwsemPendRead(h, 1);
        (VOID)LOS_RwsemPostRead(h);
        (VOID)LOS_RwsemPendWrite(h, 1);
        (VOID)LOS_RwsemPostWrite(h);
        (VOID)LOS_RwsemDelete(h);
    }
    if ((data[4] & 0x7) == 0) { /* write-hold, read-block (2 ticks), downgrade segment; low frequency */
        UINT32 h2 = 0;
        if (LOS_RwsemCreate(&h2) == LOS_OK) {
            if (LOS_RwsemPendWrite(h2, 0) == LOS_OK) {
                (VOID)LOS_RwsemPendRead(h2, 2);
                (VOID)LOS_RwsemDowngradeWrite(h2);
                (VOID)LOS_RwsemPostRead(h2);
            }
            (VOID)LOS_RwsemDelete(h2);
        }
    }
    (VOID)LOS_RwsemPendRead(LOSCFG_BASE_IPC_SEM_LIMIT + 1, 0); /* out-of-range error branch */
    return 0;
}
static const UINT8 kRwsemSeed[] = { 0x00, 0, 0, 0, 0x01 };
static const DtfuzzTarget kRwsem = {
    "rwsem_family", RwsemFamilyOneInput, kRwsemSeed, sizeof(kRwsemSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosRwsem, "ItDtfuzzLosRwsem", kRwsem, TEST_LOS, TEST_FN_KERNEL_RWSEM)
#endif /* LOSCFG_BASE_IPC_RWSEM */

static int TickFamilyOneInput(const uint8_t *data, size_t size)
{
    if (size < 5) { return 0; }
    UINT32 ticks = DtfuzzRdU32(data, size, 0);
    (VOID)LOS_TickCountGet();
    (VOID)LOS_SysCycleGet();
    (VOID)LOS_Tick2MS(ticks);
    (VOID)LOS_MS2Tick(ticks);
    (VOID)LOS_CyclePerTickGet();
    (VOID)LOS_CurrNanosec();
    UINT32 hi = 0, lo = 0;
    LOS_GetCpuCycle(&hi, &lo);
    if (data[4] & 1) {
        LOS_UDelay(10);
        LOS_MDelay(1);
    }
    return 0;
}
static const UINT8 kTickSeed[] = { 0x64, 0, 0, 0, 0x00 };
static const DtfuzzTarget kTick = {
    "tick_family", TickFamilyOneInput, kTickSeed, sizeof(kTickSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosTickTime, "ItDtfuzzLosTickTime", kTick, TEST_LOS, TEST_FN_KERNEL_TIME)

VOID ItSuiteDtfuzzLosMisc(VOID)
{
    ItDtfuzzLosAtomic();
    ItDtfuzzLosHwi();
    ItDtfuzzLosIntLock();
#ifdef LOSCFG_BASE_IPC_RWSEM
    ItDtfuzzLosRwsem();
#endif
    ItDtfuzzLosTickTime();
}
