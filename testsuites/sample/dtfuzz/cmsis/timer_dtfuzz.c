/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* cmsis/timer_dtfuzz.c -- CMSIS 定时器 1 目标（移植 ostimernew_start_stop_isrunning_delete）。
 * 类型/周期字节驱动；stop 先于 delete（回调不残留）。 */

#include "dtfuzz.h"
#include "osTest.h"
#include "cmsis_os2.h"

static void FzCmsisTimerCb(void *arg) { (VOID)arg; }

static int CmsisTimerOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    osTimerType_t type = (DtfuzzRdU32(data, size, 0) & 1) ? osTimerPeriodic : osTimerOnce;
    osTimerId_t tid = osTimerNew(FzCmsisTimerCb, type, NULL, NULL);
    if (tid == NULL) { return 0; }
    (VOID)osTimerStart(tid, DtfuzzRdU32(data, size, 4) % 8 + 1);
    (VOID)osTimerIsRunning(tid);
    (VOID)osTimerStop(tid);
    (VOID)osTimerGetName(tid);
    (VOID)osTimerDelete(tid);
    return 0;
}
static const UINT8 kCmsisTimerSeed[] = { 0x01, 0, 0, 0, 0x03, 0, 0, 0 };
static const DtfuzzTarget kCmsisTimer = {
    "cmsis_timer", CmsisTimerOneInput, kCmsisTimerSeed, sizeof(kCmsisTimerSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisTimer, "ItDtfuzzCmsisTimer", kCmsisTimer, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

VOID ItSuiteDtfuzzCmsisTimer(VOID)
{
    ItDtfuzzCmsisTimer();
}
