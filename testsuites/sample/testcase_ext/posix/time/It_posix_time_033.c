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
#include "tzdst.h"

#define DST_TEST_UTC_TIME 1780272000
#define DST_TEST_YEAR 2026
/* dst_inquire takes a tm_year-style year (years since 1900) */
#define DST_TEST_YEAR_TM (DST_TEST_YEAR - 1900)

/* Summary: localtime_r(&timeVal); expects OK/8/9, tmLocal.tm_isdst=1. */
static UINT32 Testcase(VOID)
{
    time_t timeVal = DST_TEST_UTC_TIME;
    struct tm tmLocal;
    struct tm tmGmt;
    struct tm dstStart;
    struct tm dstEnd;
    INT32 ret;

    /* no DST by default: local = UTC + 8h */
    (VOID)localtime_r(&timeVal, &tmLocal);
    (VOID)gmtime_r(&timeVal, &tmGmt);
    ICUNIT_ASSERT_EQUAL((INT32)(tmLocal.tm_hour - tmGmt.tm_hour), 8, tmLocal.tm_hour);

    /* enable DST: +1h between "Feb-03 03:00:00" and the 1st Friday of Oct 02:59:59 */
    ret = dst_enable("Feb-03 03:00:00", "Oct-1st-Fri 02:59:59", 3600);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    /* inside the DST period: one extra hour */
    (VOID)localtime_r(&timeVal, &tmLocal);
    ICUNIT_ASSERT_EQUAL(tmLocal.tm_isdst, 1, tmLocal.tm_isdst);
    ICUNIT_ASSERT_EQUAL((INT32)(tmLocal.tm_hour - tmGmt.tm_hour), 9, tmLocal.tm_hour);

    /* inquire the DST period of 2026 (local wall time); the year argument
     * is tm_year-style, i.e. years since 1900 */
    ret = dst_inquire(DST_TEST_YEAR_TM, &dstStart, &dstEnd);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(dstStart.tm_mon, 1, dstStart.tm_mon);
    ICUNIT_ASSERT_EQUAL(dstStart.tm_mday, 3, dstStart.tm_mday);
    ICUNIT_ASSERT_EQUAL(dstStart.tm_hour, 3, dstStart.tm_hour);
    ICUNIT_ASSERT_EQUAL(dstEnd.tm_mon, 9, dstEnd.tm_mon);
    ICUNIT_ASSERT_EQUAL(dstEnd.tm_hour, 2, dstEnd.tm_hour);
    ICUNIT_ASSERT_EQUAL(dstEnd.tm_min, 59, dstEnd.tm_min);

    /* disable DST again */
    ret = dst_disable();
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    (VOID)localtime_r(&timeVal, &tmLocal);
    ICUNIT_ASSERT_EQUAL((INT32)(tmLocal.tm_hour - tmGmt.tm_hour), 8, tmLocal.tm_hour);

    return LOS_OK;
}

VOID ItPosixTime033(void)
{
    TEST_ADD_CASE("ItPosixTime033", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
