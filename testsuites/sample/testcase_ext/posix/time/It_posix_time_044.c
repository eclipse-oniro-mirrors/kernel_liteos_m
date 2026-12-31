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


#include "It_posix_time.h"
#include <limits.h>
#include "time64.h"

#define TIME044_BIG     (100000000000000000LL)
#define TIME044_YEAR3K  (1000000000000LL)
#define TIME044_TM_YEAR_33658 31758             /* 33658 - 1900 */

extern long timezone;

/* Summary: gmtime64_r(&t); expects (UINTPTR)NULL/(UINTPTR)&tmOut/..., errno=EOVERFLOW. */
static UINT32 Testcase(VOID)
{
    struct tm tmOut = {0};
    struct tm *tmRet = NULL;
    time64_t t;
    time64_t tRet;

    t = (time64_t)TIME044_BIG;
    errno = 0;
    tmRet = gmtime64_r(&t, &tmOut);
    ICUNIT_ASSERT_EQUAL((UINTPTR)tmRet, (UINTPTR)NULL, (UINTPTR)tmRet);
    ICUNIT_ASSERT_EQUAL(errno, EOVERFLOW, errno);

    errno = 0;
    tmRet = localtime64_r(&t, &tmOut);
    ICUNIT_ASSERT_EQUAL((UINTPTR)tmRet, (UINTPTR)NULL, (UINTPTR)tmRet);
    ICUNIT_ASSERT_EQUAL(errno, EOVERFLOW, errno);

    t = (time64_t)TIME044_YEAR3K;
    (VOID)memset_s(&tmOut, sizeof(tmOut), 0, sizeof(tmOut));
    tmRet = gmtime64_r(&t, &tmOut);
    ICUNIT_ASSERT_EQUAL((UINTPTR)tmRet, (UINTPTR)&tmOut, (UINTPTR)tmRet);
    ICUNIT_ASSERT_EQUAL(tmOut.tm_year, TIME044_TM_YEAR_33658, tmOut.tm_year);

    tRet = mktime64(&tmOut);
    ICUNIT_ASSERT_NOT_EQUAL(tRet, (time64_t)-1, (INT64)tRet);
    ICUNIT_ASSERT_EQUAL((INT64)(tRet - t), (INT64)timezone, (INT64)(tRet - t));

    (VOID)memset_s(&tmOut, sizeof(tmOut), 0, sizeof(tmOut));
    tmOut.tm_year = INT_MAX;
    tmOut.tm_mon = INT_MAX;
    tmOut.tm_mday = 1;
    errno = 0;
    tRet = mktime64(&tmOut);
    ICUNIT_ASSERT_EQUAL((INT64)tRet, (INT64)-1, (INT64)tRet);
    ICUNIT_ASSERT_EQUAL(errno, EOVERFLOW, errno);

    return LOS_OK;
}

VOID ItPosixTime044(VOID)
{
    TEST_ADD_CASE("ItPosixTime044", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
