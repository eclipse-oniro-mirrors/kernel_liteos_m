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

#define RTC043_TICK     0x100000
#define RTC043_SEC      1593561600
#define RTC043_TZ_EAST8 (-28800)
#define RTC043_SET_SEC  1600000000

static INT32 Rtc043GetTimeOkHook(UINT64 *usec)
{
    *usec = (UINT64)RTC043_SEC * 1000000; /* 1000000: us per sec */
    return 0;
}

static INT32 Rtc043GetTimeErrHook(UINT64 *usec)
{
    (VOID)usec;
    return 1;
}

static INT32 Rtc043SetTimeFailHook(UINT64 msec, UINT64 *usec)
{
    (VOID)msec;
    (VOID)usec;
    return -1;
}

static INT32 Rtc043SetTimeOkHook(UINT64 msec, UINT64 *usec)
{
    (VOID)msec;
    (VOID)usec;
    return 0;
}

static UINT64 Rtc043GetTickHook(VOID)
{
    return RTC043_TICK;
}

static INT32 Rtc043GetTimezoneHook(INT32 *tz)
{
    *tz = RTC043_TZ_EAST8;
    return 0;
}

/* Summary: settimeofday(NULL); expects OK/(UINT64)RTC043_TICK/(INT64)RTC043_SEC/..., tv.tv_usec=0. */
static UINT32 Testcase(VOID)
{
    struct RtcTimeHook cfgA = {0};
    struct RtcTimeHook cfgB = {0};
    struct RtcTimeHook cfgEmpty = {0};
    struct timeval tv = {0};
    struct timezone tz = {0};
    struct timezone tzSave = {0};
    struct tm localTm = {0};
    time_t t = (time_t)RTC043_SEC;
    time_t timeRet;
    clock_t clk;
    INT32 ret;

    ret = gettimeofday(NULL, &tzSave);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    cfgA.RtcGetTickHook = Rtc043GetTickHook;
    cfgA.RtcGetTimeHook = Rtc043GetTimeOkHook;
    cfgA.RtcSetTimeHook = Rtc043SetTimeFailHook;
    cfgA.RtcGetTimezoneHook = Rtc043GetTimezoneHook;
    LOS_RtcHookRegister(&cfgA);

    clk = clock();
    ICUNIT_GOTO_EQUAL((UINT64)clk, (UINT64)RTC043_TICK, (UINT64)clk, EXIT);

    ret = gettimeofday(&tv, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((INT64)tv.tv_sec, (INT64)RTC043_SEC, (INT64)tv.tv_sec, EXIT);
    ICUNIT_GOTO_EQUAL(tv.tv_usec, 0, tv.tv_usec, EXIT);

    (VOID)memset_s(&tz, sizeof(tz), 0, sizeof(tz));
    ret = gettimeofday(NULL, &tz);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(tz.tz_minuteswest, RTC043_TZ_EAST8 / 60, tz.tz_minuteswest, EXIT);

    (VOID)memset_s(&localTm, sizeof(localTm), 0, sizeof(localTm));
    (VOID)localtime_r(&t, &localTm);
    ICUNIT_GOTO_EQUAL(localTm.tm_hour, 8, localTm.tm_hour, EXIT); /* 8: UTC+8 */
    ICUNIT_GOTO_EQUAL(localTm.tm_mday, 1, localTm.tm_mday, EXIT);

    tv.tv_sec = (time_t)RTC043_SET_SEC;
    tv.tv_usec = 0;
    ret = settimeofday(&tv, NULL);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    cfgB.RtcGetTickHook = Rtc043GetTickHook;
    cfgB.RtcGetTimeHook = Rtc043GetTimeErrHook;
    cfgB.RtcSetTimeHook = Rtc043SetTimeOkHook;
    LOS_RtcHookRegister(&cfgB);

    ret = settimeofday(&tv, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    timeRet = time(NULL);
    ICUNIT_GOTO_EQUAL((INT64)timeRet, (INT64)RTC043_SET_SEC, (INT64)timeRet, EXIT);

EXIT:
    LOS_RtcHookRegister(&cfgEmpty);
    (VOID)settimeofday(NULL, &tzSave);
    return LOS_OK;
}

VOID ItPosixTime043(VOID)
{
    TEST_ADD_CASE("ItPosixTime043", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
