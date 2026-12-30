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

/* Summary: mktime(&tmVal); expects result=(time_t)-31564800. */
static UINT32 Testcase(VOID)
{
    struct tm tmVal = {0};
    time_t result;

    /* mktime now normalizes out-of-range fields instead of failing
     * with EOVERFLOW, aligned with the vendor libc (POSIX normalization) */

    tmVal.tm_year = 69;
    tmVal.tm_mon = 0;
    tmVal.tm_mday = 1;
    tmVal.tm_hour = 0;
    tmVal.tm_min = 0;
    tmVal.tm_sec = 0;
    tmVal.__tm_gmtoff = 0;
    tmVal.__tm_zone = NULL;
    result = mktime(&tmVal);
    ICUNIT_ASSERT_EQUAL(result, (time_t)-31564800, result);

    tmVal.tm_year = 70;
    tmVal.tm_mon = 0;
    tmVal.tm_mday = 1;
    tmVal.tm_hour = 0;
    tmVal.tm_min = 0;
    tmVal.tm_sec = 61;
    tmVal.__tm_gmtoff = 0;
    tmVal.__tm_zone = NULL;
    result = mktime(&tmVal);
    ICUNIT_ASSERT_EQUAL(result, (time_t)-28739, result);

    tmVal.tm_year = 70;
    tmVal.tm_mon = -1;
    tmVal.tm_mday = 1;
    tmVal.tm_hour = 0;
    tmVal.tm_min = 0;
    tmVal.tm_sec = 0;
    tmVal.__tm_gmtoff = 0;
    tmVal.__tm_zone = NULL;
    result = mktime(&tmVal);
    ICUNIT_ASSERT_EQUAL(result, (time_t)-2707200, result);

    tmVal.tm_year = 70;
    tmVal.tm_mon = 12;
    tmVal.tm_mday = 1;
    tmVal.tm_hour = 0;
    tmVal.tm_min = 0;
    tmVal.tm_sec = 0;
    tmVal.__tm_gmtoff = 0;
    tmVal.__tm_zone = NULL;
    result = mktime(&tmVal);
    ICUNIT_ASSERT_EQUAL(result, (time_t)31507200, result);

    return LOS_OK;
}

VOID ItPosixTime024(void)
{
    TEST_ADD_CASE("ItPosixTime024", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
