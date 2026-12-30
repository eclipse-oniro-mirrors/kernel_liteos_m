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
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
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

#define _GNU_SOURCE
#include "It_posix_time.h"
#include "rtc_time_hook.h"
#include "sys/time.h"

#define RTC_TEST_USEC       (1593561600ULL * 1000000ULL)
#define RTC_TEST_SEC        1593561600
#define RTC_FALLBACK_SEC    1600000000

static UINT64 g_setHookMsec = 0;
static UINT64 g_setHookUsec = 0;

static INT32 RtcGetTimeOkHook(UINT64 *usec)
{
    *usec = RTC_TEST_USEC;
    return 0;
}

static INT32 RtcGetTimeErrHook(UINT64 *usec)
{
    (VOID)usec;
    return 1;
}

static INT32 RtcSetTimeOkHook(UINT64 msec, UINT64 *usec)
{
    g_setHookMsec = msec;
    g_setHookUsec = *usec;
    return 0;
}

/* Summary: settimeofday with the success stub; expects the seconds to read back as RTC_TEST_SEC. */
static UINT32 Testcase(VOID)
{
    time_t timerVal = 0;
    time_t retSec;
    struct timeval tv = {0};
    INT32 ret32;
    struct RtcTimeHook cfgEmpty = {0};
    struct RtcTimeHook cfgGetOk = {0};
    struct RtcTimeHook cfgGetErr = {0};

    cfgGetOk.RtcGetTimeHook = RtcGetTimeOkHook;
    cfgGetErr.RtcGetTimeHook = RtcGetTimeErrHook;
    cfgGetErr.RtcSetTimeHook = RtcSetTimeOkHook;

    LOS_RtcHookRegister(&cfgGetOk);
    retSec = time(NULL);
    ICUNIT_GOTO_EQUAL(retSec, (time_t)RTC_TEST_SEC, retSec, EXIT);

    timerVal = 0;
    retSec = time(&timerVal);
    ICUNIT_GOTO_EQUAL(retSec, (time_t)RTC_TEST_SEC, retSec, EXIT);
    ICUNIT_GOTO_EQUAL(timerVal, (time_t)RTC_TEST_SEC, timerVal, EXIT);

    LOS_RtcHookRegister(NULL);
    retSec = time(NULL);
    ICUNIT_GOTO_EQUAL(retSec, (time_t)RTC_TEST_SEC, retSec, EXIT);

    LOS_RtcHookRegister(&cfgGetErr);
    tv.tv_sec = RTC_FALLBACK_SEC;
    tv.tv_usec = 0;
    errno = 0;
    ret32 = settimeofday(&tv, NULL);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT);
    ICUNIT_GOTO_EQUAL(g_setHookMsec, (UINT64)RTC_FALLBACK_SEC * 1000, g_setHookMsec, EXIT);
    ICUNIT_GOTO_EQUAL(g_setHookUsec, (UINT64)RTC_FALLBACK_SEC * 1000000, g_setHookUsec, EXIT);

    timerVal = 0;
    retSec = time(&timerVal);
    ICUNIT_GOTO_EQUAL(retSec, (time_t)RTC_FALLBACK_SEC, retSec, EXIT);
    ICUNIT_GOTO_EQUAL(timerVal, (time_t)RTC_FALLBACK_SEC, timerVal, EXIT);

    LOS_RtcHookRegister(&cfgEmpty);
    retSec = time(NULL);
    ICUNIT_GOTO_NOT_EQUAL(retSec, (time_t)-1, retSec, EXIT);

EXIT:
    LOS_RtcHookRegister(&cfgEmpty);
    return LOS_OK;
}

VOID ItPosixTime037(void)
{
    TEST_ADD_CASE("ItPosixTime037", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
