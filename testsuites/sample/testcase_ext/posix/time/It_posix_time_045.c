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
#include "time64.h"
#include "tzdst.h"

#define DST045_START_STR   "Mar-01 00:00:00"
#define DST045_END_STR     "Oct-01 00:00:00"
#define DST045_FORWARD_SEC 3600
#define DST045_YEAR_TM     126 /* 2026 */

/* Summary: mktime64(&inTm); expects OK/(INT64)DST045_FORWARD_SEC, t0!=(time64_t)-1. */
static UINT32 Testcase(VOID)
{
    struct tm inTm = {0};
    struct tm dstOn = {0};
    struct tm dstOff = {0};
    struct tm *tmRet = NULL;
    time64_t t0;
    time64_t tDst;

    INT32 ret = dst_enable(DST045_START_STR, DST045_END_STR, DST045_FORWARD_SEC);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    inTm.tm_year = DST045_YEAR_TM;
    inTm.tm_mon = 5;    /* 5: June */
    inTm.tm_mday = 15;
    inTm.tm_hour = 12;
    inTm.tm_isdst = 0;
    t0 = mktime64(&inTm);
    ICUNIT_GOTO_NOT_EQUAL(t0, (time64_t)-1, (INT64)t0, EXIT);

    tmRet = localtime64_r(&t0, &dstOn);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)tmRet, (UINTPTR)NULL, (UINTPTR)tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(dstOn.tm_isdst, 1, dstOn.tm_isdst, EXIT);
    ICUNIT_GOTO_EQUAL(dstOn.tm_hour, 13, dstOn.tm_hour, EXIT);

    tmRet = localtime64(&t0);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)tmRet, (UINTPTR)NULL, (UINTPTR)tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(tmRet->tm_isdst, 1, tmRet->tm_isdst, EXIT);

    inTm.tm_year = DST045_YEAR_TM;
    inTm.tm_mon = 5;
    inTm.tm_mday = 15;
    inTm.tm_hour = 12;
    inTm.tm_isdst = 1;
    tDst = mktime64(&inTm);
    ICUNIT_GOTO_NOT_EQUAL(tDst, (time64_t)-1, (INT64)tDst, EXIT);
    ICUNIT_GOTO_EQUAL((INT64)(t0 - tDst), (INT64)DST045_FORWARD_SEC, (INT64)(t0 - tDst),
                      EXIT);

    ret = dst_disable();
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    tmRet = localtime64_r(&t0, &dstOff);
    ICUNIT_GOTO_NOT_EQUAL((UINTPTR)tmRet, (UINTPTR)NULL, (UINTPTR)tmRet, EXIT);
    ICUNIT_GOTO_EQUAL(dstOff.tm_isdst, 0, dstOff.tm_isdst, EXIT);
    ICUNIT_GOTO_EQUAL((INT64)(dstOn.__tm_gmtoff - dstOff.__tm_gmtoff),
                      (INT64)DST045_FORWARD_SEC, (INT64)(dstOn.__tm_gmtoff - dstOff.__tm_gmtoff),
                      EXIT);

EXIT:
    (VOID)dst_disable();
    return LOS_OK;
}

VOID ItPosixTime045(VOID)
{
    TEST_ADD_CASE("ItPosixTime045", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
