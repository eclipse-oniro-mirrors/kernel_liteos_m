/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* cmsis/sem_dtfuzz.c -- CMSIS 信号量 1 目标（移植 ossemaphorenew_acquire_release_delete）。
 * count/max 字节驱动；只操作自建 id（野 id/双删探针留旧套件隔离）。 */

#include "dtfuzz.h"
#include "osTest.h"
#include "cmsis_os2.h"

static int CmsisSemOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    UINT32 count = DtfuzzRdU32(data, size, 0) % 32 + 1;
    UINT32 max = DtfuzzRdU32(data, size, 4) % 4;
    osSemaphoreId_t sid = osSemaphoreNew(count, max, NULL);
    if (sid == NULL) { return 0; }
    (VOID)osSemaphoreAcquire(sid, 1);
    (VOID)osSemaphoreRelease(sid);
    (VOID)osSemaphoreGetCount(sid);
    (VOID)osSemaphoreGetName(sid);
    (VOID)osSemaphoreDelete(sid);
    return 0;
}
static const UINT8 kCmsisSemSeed[] = { 0x04, 0, 0, 0, 0x01, 0, 0, 0 };
static const DtfuzzTarget kCmsisSem = {
    "cmsis_sem", CmsisSemOneInput, kCmsisSemSeed, sizeof(kCmsisSemSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisSem, "ItDtfuzzCmsisSem", kCmsisSem, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

VOID ItSuiteDtfuzzCmsisSem(VOID)
{
    ItDtfuzzCmsisSem();
}
