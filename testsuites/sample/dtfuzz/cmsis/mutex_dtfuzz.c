/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* cmsis/mutex_dtfuzz.c -- CMSIS 互斥锁 1 目标（移植 osmutexnew_acquire_release_getowner_delete）。 */

#include "dtfuzz.h"
#include "osTest.h"
#include "cmsis_os2.h"

static int CmsisMutexOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    osMutexId_t mid = osMutexNew(NULL);
    if (mid == NULL) { return 0; }
    (VOID)osMutexAcquire(mid, 1);
    (VOID)osMutexRelease(mid);
    (VOID)osMutexGetOwner(mid);
    (VOID)osMutexGetName(mid);
    (VOID)osMutexDelete(mid);
    return 0;
}
static const UINT8 kCmsisMutexSeed[] = { 0x00 };
static const DtfuzzTarget kCmsisMutex = {
    "cmsis_mutex", CmsisMutexOneInput, kCmsisMutexSeed, sizeof(kCmsisMutexSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisMutex, "ItDtfuzzCmsisMutex", kCmsisMutex, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

VOID ItSuiteDtfuzzCmsisMutex(VOID)
{
    ItDtfuzzCmsisMutex();
}
