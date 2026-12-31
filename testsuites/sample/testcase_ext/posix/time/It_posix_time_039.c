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
#include "tzdst.h"

#define DST_START_STR   "Mar-01 00:00:00"
#define DST_END_STR     "Oct-01 00:00:00"
#define DST_FORWARD_SEC 3600
#define DST_TEST_YEAR_TM    126

/* Summary: mktime(isdst=0); expects OK/-1/1, dstStart.tm_mon=2. */
static UINT32 Testcase(VOID)
{
    struct tm dstStart = {0};
    struct tm dstEnd = {0};
    struct tm inTm = {0};
    struct tm back = {0};
    struct tm gmtT = {0};
    struct tm gmtBase = {0};
    time_t dstStartUtc;
    time_t dstEndUtc;
    time_t base;
    time_t t;
    time_t timeVal;
    INT32 ret;
    struct tm *tmRet = NULL;

    ret = dst_inquire(DST_TEST_YEAR_TM, &dstStart, &dstEnd);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = dst_enable(DST_START_STR, DST_END_STR, DST_FORWARD_SEC);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = dst_inquire(DST_TEST_YEAR_TM, &dstStart, &dstEnd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(dstStart.tm_mon, 2, dstStart.tm_mon, EXIT);  /* 2: March */
    ICUNIT_GOTO_EQUAL(dstStart.tm_mday, 1, dstStart.tm_mday, EXIT);
    ICUNIT_GOTO_EQUAL(dstStart.tm_hour, 0, dstStart.tm_hour, EXIT);
    ICUNIT_GOTO_EQUAL(dstEnd.tm_mon, 9, dstEnd.tm_mon, EXIT);      /* 9: October */
    ICUNIT_GOTO_EQUAL(dstEnd.tm_mday, 1, dstEnd.tm_mday, EXIT);
    ICUNIT_GOTO_EQUAL(dstEnd.tm_hour, 0, dstEnd.tm_hour, EXIT);

    dstStart.tm_isdst = 0;
    dstStartUtc = mktime(&dstStart);
    ICUNIT_GOTO_NOT_EQUAL(dstStartUtc, (time_t)-1, dstStartUtc, EXIT);
    dstEnd.tm_isdst = 0;
    dstEndUtc = mktime(&dstEnd);
    ICUNIT_GOTO_NOT_EQUAL(dstEndUtc, (time_t)-1, dstEndUtc, EXIT);

    timeVal = dstStartUtc - 1;
    tmRet = localtime_r(&timeVal, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 0, back.tm_isdst, EXIT);

    timeVal = dstStartUtc;
    tmRet = localtime_r(&timeVal, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 1, back.tm_isdst, EXIT);

    timeVal = dstEndUtc - 1;
    tmRet = localtime_r(&timeVal, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 1, back.tm_isdst, EXIT);

    timeVal = dstEndUtc;
    tmRet = localtime_r(&timeVal, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 0, back.tm_isdst, EXIT);

    timeVal = dstEndUtc + 1;
    tmRet = localtime_r(&timeVal, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 0, back.tm_isdst, EXIT);

    inTm.tm_year = DST_TEST_YEAR_TM;
    inTm.tm_mon = 5;
    inTm.tm_mday = 15;
    inTm.tm_hour = 12;
    inTm.tm_isdst = 0;
    base = mktime(&inTm);
    ICUNIT_GOTO_NOT_EQUAL(base, (time_t)-1, base, EXIT);

    inTm.tm_year = DST_TEST_YEAR_TM;
    inTm.tm_mon = 5;
    inTm.tm_mday = 15;
    inTm.tm_hour = 12;
    inTm.tm_isdst = 1;
    t = mktime(&inTm);
    ICUNIT_GOTO_EQUAL(t, base - DST_FORWARD_SEC, t, EXIT);

    tmRet = localtime_r(&t, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_year, DST_TEST_YEAR_TM, back.tm_year, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_mon, 5, back.tm_mon, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_mday, 15, back.tm_mday, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_hour, 12, back.tm_hour, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_min, 0, back.tm_min, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_sec, 0, back.tm_sec, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 1, back.tm_isdst, EXIT);

    tmRet = gmtime_r(&t, &gmtT);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    tmRet = gmtime_r(&base, &gmtBase);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL((gmtBase.tm_hour - gmtT.tm_hour + 24) % 24, 1, gmtT.tm_hour, EXIT);

    inTm.tm_year = DST_TEST_YEAR_TM;
    inTm.tm_mon = 2;
    inTm.tm_mday = 1;
    inTm.tm_hour = 0;
    inTm.tm_min = 30;
    inTm.tm_sec = 0;
    inTm.tm_isdst = -1;
    t = mktime(&inTm);
    ICUNIT_GOTO_NOT_EQUAL(t, (time_t)-1, t, EXIT);
    tmRet = localtime_r(&t, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_mday, 1, back.tm_mday, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_hour, 1, back.tm_hour, EXIT);  /* 00:30 -> 01:30 */
    ICUNIT_GOTO_EQUAL(back.tm_min, 30, back.tm_min, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 1, back.tm_isdst, EXIT);

    inTm.tm_year = DST_TEST_YEAR_TM;
    inTm.tm_mon = 9;
    inTm.tm_mday = 1;
    inTm.tm_hour = 0;
    inTm.tm_min = 30;
    inTm.tm_sec = 0;
    inTm.tm_isdst = -1;
    t = mktime(&inTm);
    ICUNIT_GOTO_NOT_EQUAL(t, (time_t)-1, t, EXIT);
    tmRet = localtime_r(&t, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_mday, 1, back.tm_mday, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_hour, 0, back.tm_hour, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_min, 30, back.tm_min, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 1, back.tm_isdst, EXIT);

    inTm.tm_year = DST_TEST_YEAR_TM;
    inTm.tm_mon = 11;
    inTm.tm_mday = 15;
    inTm.tm_hour = 12;
    inTm.tm_min = 0;
    inTm.tm_sec = 0;
    inTm.tm_isdst = 0;
    base = mktime(&inTm);
    ICUNIT_GOTO_NOT_EQUAL(base, (time_t)-1, base, EXIT);
    tmRet = localtime_r(&base, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_mon, 11, back.tm_mon, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_mday, 15, back.tm_mday, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_hour, 12, back.tm_hour, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 0, back.tm_isdst, EXIT);

    inTm.tm_year = DST_TEST_YEAR_TM;
    inTm.tm_mon = 11;
    inTm.tm_mday = 15;
    inTm.tm_hour = 12;
    inTm.tm_min = 0;
    inTm.tm_sec = 0;
    inTm.tm_isdst = 1;
    t = mktime(&inTm);
    ICUNIT_GOTO_EQUAL(t, base - DST_FORWARD_SEC, t, EXIT);

    ret = dst_disable();
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = dst_inquire(DST_TEST_YEAR_TM, &dstStart, &dstEnd);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    timeVal = dstStartUtc;
    tmRet = localtime_r(&timeVal, &back);
    ICUNIT_GOTO_NOT_EQUAL(tmRet, NULL, tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_isdst, 0, back.tm_isdst, EXIT);

EXIT:
    (VOID)dst_disable();
    return LOS_OK;
}

VOID ItPosixTime039(void)
{
    TEST_ADD_CASE("ItPosixTime039", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
