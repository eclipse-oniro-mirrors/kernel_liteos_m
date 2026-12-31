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
#include "tzdst.h"

#define DST047_YEAR_TM 126 /* 2026 */

/* Summary: mktime(&inTm); expects OK/-1, startTm.tm_mon=2. */
static UINT32 Testcase(VOID)
{
    struct tm startTm = {0};
    struct tm endTm = {0};
    struct tm inTm = {0};
    struct tm back = {0};
    struct tm *tmRet = NULL;
    time_t t0;
    time_t tDst;
    time_t neg = (time_t)-100000;
    INT32 ret;

    ret = dst_inquire(DST047_YEAR_TM, &startTm, &endTm);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = dst_enable("Feb-3x 03:00:00", "Mar-01 03:00:00", 3600);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = dst_enable("Feb-30 03:00:00", "Mar-01 03:00:00", 3600);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    ret = dst_enable("Mar-1st-Sun 02:00:00", "Nov-5th-Fri 02:59:59", 3600);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (VOID)memset_s(&startTm, sizeof(startTm), 0, sizeof(startTm));
    (VOID)memset_s(&endTm, sizeof(endTm), 0, sizeof(endTm));
    ret = dst_inquire(DST047_YEAR_TM, &startTm, &endTm);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(startTm.tm_mon, 2, startTm.tm_mon, EXIT);   /* 2: March */
    ICUNIT_GOTO_EQUAL(startTm.tm_mday, 1, startTm.tm_mday, EXIT);
    ICUNIT_GOTO_EQUAL(endTm.tm_mon, 10, endTm.tm_mon, EXIT);      /* 10: November */
    ICUNIT_GOTO_EQUAL(endTm.tm_mday, 27, endTm.tm_mday, EXIT);

    ret = dst_inquire(DST047_YEAR_TM, NULL, &endTm);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    (VOID)memset_s(&startTm, sizeof(startTm), 0, sizeof(startTm));
    (VOID)memset_s(&endTm, sizeof(endTm), 0, sizeof(endTm));
    ret = dst_inquire(INT_MAX, &startTm, &endTm);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(startTm.tm_year, INT_MAX, startTm.tm_year, EXIT);

    inTm.tm_year = DST047_YEAR_TM;
    inTm.tm_mon = 5;
    inTm.tm_mday = 15;
    inTm.tm_hour = 12;
    inTm.tm_isdst = 0;
    t0 = mktime(&inTm);
    ICUNIT_GOTO_NOT_EQUAL(t0, (time_t)-1, t0, EXIT);
    inTm.tm_isdst = 1;
    tDst = mktime(&inTm);
    ICUNIT_GOTO_NOT_EQUAL(tDst, (time_t)-1, tDst, EXIT);
    ICUNIT_GOTO_EQUAL(t0 - tDst, 3600, t0 - tDst, EXIT);

    (VOID)memset_s(&back, sizeof(back), 0, sizeof(back));
    tmRet = localtime_r(&neg, &back);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)tmRet, (UINTPTR)NULL, (UINTPTR)tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(back.tm_year, 69, back.tm_year, EXIT); /* 69: 1969 */

EXIT:
    (VOID)dst_disable();
    return LOS_OK;
}

VOID ItPosixTime047(VOID)
{
    TEST_ADD_CASE("ItPosixTime047", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
