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

extern long timezone;

static INT32 g_tzHookRecv = 0;
static UINT32 g_tzHookCalls = 0;

static INT32 RtcSetTimezoneHookStub(INT32 tz)
{
    g_tzHookRecv = tz;
    g_tzHookCalls++;
    return 0;
}

/* Summary: settimeofday(NULL); expects ret32=-1. */
static UINT32 Testcase(VOID)
{
    struct timeval tv = {0};
    struct timezone tz = {0};
    struct timezone tzRestore = {0};
    INT32 ret32;
    long tzSaved = timezone;
    struct RtcTimeHook cfgEmpty = {0};
    struct RtcTimeHook cfgTz = {0};

    cfgTz.RtcSetTimezoneHook = RtcSetTimezoneHookStub;

    errno = 0;
    ret32 = settimeofday(NULL, NULL);
    ICUNIT_GOTO_EQUAL(ret32, -1, ret32, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EFAULT, errno, EXIT);

    tv.tv_sec = 0;
    tv.tv_usec = 1000000;
    errno = 0;
    ret32 = settimeofday(&tv, NULL);
    ICUNIT_GOTO_EQUAL(ret32, -1, ret32, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    tv.tv_usec = -1;
    errno = 0;
    ret32 = settimeofday(&tv, NULL);
    ICUNIT_GOTO_EQUAL(ret32, -1, ret32, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    tz.tz_minuteswest = 1000;
    tz.tz_dsttime = 0;
    errno = 0;
    ret32 = settimeofday(NULL, &tz);
    ICUNIT_GOTO_EQUAL(ret32, -1, ret32, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    /* tz_minuteswest = -900 < TIME_ZONE_MIN(-840) -> EINVAL(:936-938) */
    tz.tz_minuteswest = -900;
    errno = 0;
    ret32 = settimeofday(NULL, &tz);
    ICUNIT_GOTO_EQUAL(ret32, -1, ret32, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    LOS_RtcHookRegister(&cfgTz);
    tz.tz_minuteswest = -480; /* -480: UTC+8 */
    g_tzHookCalls = 0;
    errno = 0;
    ret32 = settimeofday(NULL, &tz);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT);
    ICUNIT_GOTO_EQUAL(g_tzHookCalls, 1, g_tzHookCalls, EXIT);
    ICUNIT_GOTO_EQUAL(g_tzHookRecv, -480 * 60, g_tzHookRecv, EXIT);
    ICUNIT_GOTO_EQUAL(timezone, -480 * 60, timezone, EXIT);

    tzRestore.tz_minuteswest = (int)(tzSaved / 60);
    tzRestore.tz_dsttime = 0;
    g_tzHookCalls = 0;
    ret32 = settimeofday(NULL, &tzRestore);
    ICUNIT_GOTO_EQUAL(ret32, 0, ret32, EXIT);
    ICUNIT_GOTO_EQUAL(g_tzHookRecv, (INT32)tzSaved, g_tzHookRecv, EXIT);
    ICUNIT_GOTO_EQUAL(timezone, tzSaved, timezone, EXIT);

EXIT:
    LOS_RtcHookRegister(&cfgEmpty);
    if (timezone != tzSaved) {
        tzRestore.tz_minuteswest = (int)(tzSaved / 60);
        tzRestore.tz_dsttime = 0;
        (VOID)settimeofday(NULL, &tzRestore);
    }
    return LOS_OK;
}

VOID ItPosixTime038(void)
{
    TEST_ADD_CASE("ItPosixTime038", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
