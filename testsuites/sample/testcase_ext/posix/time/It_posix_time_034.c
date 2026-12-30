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

#include "It_posix_time.h"
#include "time64.h"
#include "tzdst.h"

/* Summary: localtime_r/gettimeofday64/time/settimeofday64(&timeZero); expects OK/1, result.tm_year=70. */
static UINT32 Testcase(VOID)
{
    struct timeval64 tv64 = {0};
    time_t timeZero = 0;
    time_t now;
    time_t before;
    struct tm result;
    struct tm *ret = NULL;
    INT32 ret32;

    /* settimezone: "XXX+8" means UTC+8 in the vendor string format,
     * stored with POSIX sign convention (west positive) => -28800 */
    settimezone("XXX+8");
    ret = localtime_r(&timeZero, &result);
    ICUNIT_ASSERT_NOT_EQUAL(ret, NULL, ret);
    ICUNIT_ASSERT_EQUAL(result.tm_year, 70, result.tm_year);
    ICUNIT_ASSERT_EQUAL(result.tm_hour, 8, result.tm_hour);

    /* "CST-8" means UTC-8 here => +28800 */
    settimezone("CST-8");
    ret = localtime_r(&timeZero, &result);
    ICUNIT_ASSERT_NOT_EQUAL(ret, NULL, ret);
    ICUNIT_ASSERT_EQUAL(result.tm_year, 69, result.tm_year);
    ICUNIT_ASSERT_EQUAL(result.tm_mday, 31, result.tm_mday);
    ICUNIT_ASSERT_EQUAL(result.tm_hour, 16, result.tm_hour);

    /* restore the default CST(UTC+8) */
    settimezone("XXX+8");

    /* gettimeofday64 */
    ret32 = gettimeofday64(NULL, NULL);
    ICUNIT_ASSERT_EQUAL(ret32, -1, ret32);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    now = time(NULL);
    ret32 = gettimeofday64(&tv64, NULL);
    ICUNIT_ASSERT_EQUAL(ret32, 0, ret32);
    ICUNIT_ASSERT_EQUAL((now >= (time_t)tv64.tv_sec - 2) && (now <= (time_t)tv64.tv_sec + 2), 1, now);

    /* setlocalseconds: set the wall clock, then restore */
    before = time(NULL);
    ret32 = setlocalseconds((int)before + 100);
    ICUNIT_ASSERT_EQUAL(ret32, 0, ret32);
    now = time(NULL);
    ICUNIT_ASSERT_EQUAL((now >= before + 100) && (now <= before + 102), 1, now);
    ret32 = setlocalseconds((int)before);
    ICUNIT_ASSERT_EQUAL(ret32, 0, ret32);
    now = time(NULL);
    ICUNIT_ASSERT_EQUAL((now >= before) && (now <= before + 2), 1, now);

    /* settimeofday64: reject invalid input, accept valid time */
    tv64.tv_sec = (int64_t)before;
    tv64.tv_usec = 1000001;
    ret32 = settimeofday64(&tv64, NULL);
    ICUNIT_ASSERT_EQUAL(ret32, -1, ret32);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    tv64.tv_usec = 0;
    ret32 = settimeofday64(&tv64, NULL);
    ICUNIT_ASSERT_EQUAL(ret32, 0, ret32);
    now = time(NULL);
    ICUNIT_ASSERT_EQUAL((now >= before) && (now <= before + 2), 1, now);

    return LOS_OK;
}

VOID ItPosixTime034(void)
{
    TEST_ADD_CASE("ItPosixTime034", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
