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

/* Summary: clock_nanosleep(CLOCK_REALTIME); expects OK/ENOTSUP/EINVAL. */
static UINT32 Testcase(VOID)
{
    struct timespec req = {0, 10000000};
    struct timespec rem = {0, 0};
    int ret;

    ret = clock_nanosleep(CLOCK_REALTIME, 0, &req, &rem);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = clock_nanosleep(CLOCK_REALTIME, TIMER_ABSTIME, &req, &rem);
    ICUNIT_ASSERT_EQUAL(ret, ENOTSUP, ret);

    ret = clock_nanosleep(CLOCK_MONOTONIC, 0, &req, &rem);
    ICUNIT_ASSERT_EQUAL(ret, ENOTSUP, ret);

    ret = clock_nanosleep((clockid_t)9999, 0, &req, &rem);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    ret = clock_nanosleep(CLOCK_REALTIME, 2, &req, &rem);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    return LOS_OK;
}

VOID ItPosixTime017(void)
{
    TEST_ADD_CASE("ItPosixTime017", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
