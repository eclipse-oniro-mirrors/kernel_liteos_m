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

static UINT32 Testcase(VOID)
{
    time64_t timeVal = 0;
    time64_t timeZero = 0;
    time64_t beyond2038 = (time64_t)2147483648LL; /* 0x80000000, out of 32-bit time_t range */
    struct tm result;
    struct tm *ret = NULL;

    /* localtime64_r: aligned with localtime_r, timezone default CST(UTC+8) */
    ret = localtime64_r(&timeVal, &result);
    ICUNIT_ASSERT_NOT_EQUAL(ret, NULL, ret);
    ICUNIT_ASSERT_EQUAL(result.tm_year, 70, result.tm_year);
    ICUNIT_ASSERT_EQUAL(result.tm_mon, 0, result.tm_mon);
    ICUNIT_ASSERT_EQUAL(result.tm_mday, 1, result.tm_mday);
    ICUNIT_ASSERT_EQUAL(result.tm_hour, 8, result.tm_hour);
    ICUNIT_ASSERT_EQUAL(result.tm_min, 0, result.tm_min);
    ICUNIT_ASSERT_EQUAL(result.tm_sec, 0, result.tm_sec);

    /* mktime64: round trip of the localtime result (local fields) */
    timeVal = mktime64(&result);
    ICUNIT_ASSERT_EQUAL(timeVal, 0, timeVal);

    /* gmtime64_r: UTC */
    ret = gmtime64_r(&timeZero, &result);
    ICUNIT_ASSERT_NOT_EQUAL(ret, NULL, ret);
    ICUNIT_ASSERT_EQUAL(result.tm_year, 70, result.tm_year);
    ICUNIT_ASSERT_EQUAL(result.tm_mday, 1, result.tm_mday);
    ICUNIT_ASSERT_EQUAL(result.tm_hour, 0, result.tm_hour);

    /* 64-bit range: 2038-01-19 11:14:08 local (UTC+8) => 0x80000000 seconds */
    ret = localtime64_r(&beyond2038, &result);
    ICUNIT_ASSERT_NOT_EQUAL(ret, NULL, ret);
    ICUNIT_ASSERT_EQUAL(result.tm_year, 138, result.tm_year);
    ICUNIT_ASSERT_EQUAL(result.tm_hour, 11, result.tm_hour);
    ICUNIT_ASSERT_EQUAL(result.tm_min, 14, result.tm_min);
    ICUNIT_ASSERT_EQUAL(result.tm_sec, 8, result.tm_sec);

    timeVal = mktime64(&result);
    ICUNIT_ASSERT_EQUAL(timeVal, beyond2038, timeVal);

    return LOS_OK;
}

VOID ItPosixTime032(void)
{
    TEST_ADD_CASE("ItPosixTime032", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
