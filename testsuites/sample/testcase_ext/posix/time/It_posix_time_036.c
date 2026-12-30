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

extern long timezone;

/* Summary: gmtime64_r(NULL); expects NULL, ret64=(time64_t)-1. */
static UINT32 Testcase(VOID)
{
    time64_t timeVal = 0;
    time64_t ret64;
    struct tm tmBuf;
    struct timeval64 tv64;
    char *strRet = NULL;
    char buf[64];
    INT32 err;
    INT32 ret32;
    long tzSaved = timezone;

    /* NULL guards of the time64 family */
    ICUNIT_ASSERT_EQUAL(localtime64_r(NULL, &tmBuf), NULL, 0);
    ICUNIT_ASSERT_EQUAL(localtime64_r(&timeVal, NULL), NULL, 0);
    ICUNIT_ASSERT_EQUAL(gmtime64_r(NULL, &tmBuf), NULL, 0);
    ICUNIT_ASSERT_EQUAL(gmtime64_r(&timeVal, NULL), NULL, 0);

    ret64 = mktime64(NULL);
    err = errno;
    ICUNIT_ASSERT_EQUAL(ret64, (time64_t)-1, ret64);
    ICUNIT_ASSERT_EQUAL(err, EFAULT, err);

    strRet = ctime64(NULL);
    ICUNIT_ASSERT_EQUAL(strRet, NULL, 0);
    strRet = ctime64_r(NULL, buf);
    ICUNIT_ASSERT_EQUAL(strRet, NULL, 0);
    strRet = ctime64_r(&timeVal, NULL);
    ICUNIT_ASSERT_EQUAL(strRet, NULL, 0);

    /* asctime64_r rejects an out-of-range tm_mon */
    (VOID)gmtime64_r(&timeVal, &tmBuf);
    tmBuf.tm_mon = 12;
    strRet = asctime64_r(&tmBuf, buf);
    ICUNIT_ASSERT_EQUAL(strRet, NULL, 0);

    /* settimeofday64 rejects a negative seconds field */
    tv64.tv_sec = -1;
    tv64.tv_usec = 0;
    ret32 = settimeofday64(&tv64, NULL);
    ICUNIT_ASSERT_EQUAL(ret32, -1, ret32);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    /* settimezone: malformed strings keep the current timezone */
    settimezone("CST");
    ICUNIT_ASSERT_EQUAL(timezone, tzSaved, timezone);
    settimezone("CST-25:00:00");
    ICUNIT_ASSERT_EQUAL(timezone, tzSaved, timezone);
    settimezone("UTC+15:00:00");
    ICUNIT_ASSERT_EQUAL(timezone, tzSaved, timezone);

    /* a valid string applies the offset (east-positive input) */
    settimezone("UTC+09:30:00");
    ICUNIT_ASSERT_EQUAL(timezone, -9 * 3600 - 1800, timezone);

    /* restore the default CST(UTC+8) */
    settimezone("CST+08:00:00");
    ICUNIT_ASSERT_EQUAL(timezone, -8 * 3600, timezone);

    return LOS_OK;
}

VOID ItPosixTime036(void)
{
    TEST_ADD_CASE("ItPosixTime036", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
