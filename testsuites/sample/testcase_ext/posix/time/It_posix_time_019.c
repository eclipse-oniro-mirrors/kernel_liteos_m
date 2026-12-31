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

/* Summary: gmtime(&timeVal); expects result!=NULL. */
static UINT32 Testcase(VOID)
{
    time_t timeVal = 0;
    struct tm *result = NULL;

    result = gmtime(&timeVal);
    ICUNIT_ASSERT_NOT_EQUAL(result, NULL, result);
    ICUNIT_ASSERT_EQUAL(result->tm_year, 70, result->tm_year);
    ICUNIT_ASSERT_EQUAL(result->tm_mon, 0, result->tm_mon);
    ICUNIT_ASSERT_EQUAL(result->tm_mday, 1, result->tm_mday);
    ICUNIT_ASSERT_EQUAL(result->tm_hour, 0, result->tm_hour);
    ICUNIT_ASSERT_EQUAL(result->tm_min, 0, result->tm_min);
    ICUNIT_ASSERT_EQUAL(result->tm_sec, 0, result->tm_sec);
    ICUNIT_ASSERT_EQUAL(result->tm_wday, 4, result->tm_wday);

    timeVal = 86400;
    result = gmtime(&timeVal);
    ICUNIT_ASSERT_NOT_EQUAL(result, NULL, result);
    ICUNIT_ASSERT_EQUAL(result->tm_year, 70, result->tm_year);
    ICUNIT_ASSERT_EQUAL(result->tm_mon, 0, result->tm_mon);
    ICUNIT_ASSERT_EQUAL(result->tm_mday, 2, result->tm_mday);
    ICUNIT_ASSERT_EQUAL(result->tm_hour, 0, result->tm_hour);
    ICUNIT_ASSERT_EQUAL(result->tm_wday, 5, result->tm_wday);

    result = gmtime(NULL);
    ICUNIT_ASSERT_EQUAL(result, NULL, result);

    return LOS_OK;
}

VOID ItPosixTime019(void)
{
    TEST_ADD_CASE("ItPosixTime019", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
