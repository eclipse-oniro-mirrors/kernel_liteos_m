/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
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
