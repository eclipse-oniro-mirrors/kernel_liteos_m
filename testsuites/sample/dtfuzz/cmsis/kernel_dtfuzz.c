/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* cmsis/kernel_dtfuzz.c -- CMSIS 内核服务 2 目标（移植 osdelay + oskernel_getter_family）。
 * osDelay 0/1 tick + osDelayUntil(+2)：睡眠档降预算。
 * getter 族含 osKernelLock/Unlock/RestoreLock/Start 与 osMemoryPool 族。
 * osKernelInitialize 重入探针(S11)留旧套件隔离。 */

#include "dtfuzz.h"
#include "osTest.h"
#include "cmsis_os2.h"
#include "los_tick.h"

/* ---- os_delay ---- */
static int OsDelayOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    (VOID)osDelayUntil(LOS_TickCountGet() + 2);
    (VOID)osDelay(DtfuzzRdU32(data, size, 0) & 0x1);
    return 0;
}
static const UINT8 kOsDelaySeed[] = { 0x01, 0, 0, 0 };
static const DtfuzzTarget kOsDelay = {
    "os_delay", OsDelayOneInput, kOsDelaySeed, sizeof(kOsDelaySeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisOsDelay, "ItDtfuzzCmsisOsDelay", kOsDelay, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

/* ---- kernel_getter_family: 字节选择操作 ---- */
static int KernelGetterOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    switch (DtfuzzRdU32(data, size, 0) % 8) {
        case 0: {
            char idBuf[32];
            osVersion_t ver;
            (VOID)osKernelGetInfo(&ver, idBuf, sizeof(idBuf));
            break;
        }
        case 1:
            (VOID)osKernelGetState();
            (VOID)osKernelGetTickCount();
            (VOID)osKernelGetTickFreq();
            break;
        case 2:
            (VOID)osKernelGetSysTimerCount();
            (VOID)osKernelGetSysTimerFreq();
            break;
        case 3:
            (VOID)osKernelLock();
            (VOID)osKernelUnlock();
            break;
        case 4:
            (VOID)osKernelRestoreLock(0);
            break;
        case 5:
            (VOID)osKernelStart(); /* Running 态返回错误，安全 */
            break;
        case 6: {
            osMemoryPoolId_t mp = osMemoryPoolNew(2, 8, NULL);
            if (mp != NULL) {
                VOID *blk = osMemoryPoolAlloc(mp, 0);
                (VOID)osMemoryPoolGetCapacity(mp);
                (VOID)osMemoryPoolGetBlockSize(mp);
                (VOID)osMemoryPoolGetCount(mp);
                (VOID)osMemoryPoolGetSpace(mp);
                (VOID)osMemoryPoolGetName(mp);
                if (blk != NULL) { (VOID)osMemoryPoolFree(mp, blk); }
                (VOID)osMemoryPoolDelete(mp);
            }
            break;
        }
        case 7:
            (VOID)osDelay(0);
            break;
        default:
            break;
    }
    return 0;
}
static const UINT8 kKernelGetterSeed[] = { 0x00, 0, 0, 0 };
static const DtfuzzTarget kKernelGetter = {
    "kernel_getter_family", KernelGetterOneInput, kKernelGetterSeed, sizeof(kKernelGetterSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisKernelGetter, "ItDtfuzzCmsisKernelGetter", kKernelGetter, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

VOID ItSuiteDtfuzzCmsisKernel(VOID)
{
    ItDtfuzzCmsisOsDelay();
    ItDtfuzzCmsisKernelGetter();
}
