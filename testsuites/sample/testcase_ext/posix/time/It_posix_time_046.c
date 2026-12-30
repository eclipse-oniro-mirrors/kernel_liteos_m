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

extern long timezone;

/* Summary: API; expects (INT64)-28800/(INT64)-29100/... */
static UINT32 Testcase(VOID)
{
    long tzSave = timezone;
    long tzBefore;

    settimezone("UTC8");
    ICUNIT_GOTO_EQUAL((INT64)timezone, (INT64)-28800, (INT64)timezone, EXIT);

    settimezone("UTC+8:5");
    ICUNIT_GOTO_EQUAL((INT64)timezone, (INT64)-29100, (INT64)timezone, EXIT);

    settimezone("UTC+8:00:5");
    ICUNIT_GOTO_EQUAL((INT64)timezone, (INT64)-28805, (INT64)timezone, EXIT);

    tzBefore = timezone;
    settimezone(NULL);
    ICUNIT_GOTO_EQUAL((INT64)timezone, (INT64)tzBefore, (INT64)timezone, EXIT);

    settimezone("aaaaaaaaaaaaaaaa"); /* 16: overlong */
    ICUNIT_GOTO_EQUAL((INT64)timezone, (INT64)tzBefore, (INT64)timezone, EXIT);

    settimezone("UTC+x");
    ICUNIT_GOTO_EQUAL((INT64)timezone, (INT64)tzBefore, (INT64)timezone, EXIT);

EXIT:
    timezone = tzSave;
    return LOS_OK;
}

VOID ItPosixTime046(VOID)
{
    TEST_ADD_CASE("ItPosixTime046", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
