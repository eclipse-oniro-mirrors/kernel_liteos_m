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


#include "It_posix_mutex.h"
#include <time.h>

/* Summary: pthread_mutex_timedlock/pthread_mutexattr_init/pthread_mutexattr_settype; expects OK/EINVAL/EDEADLK/... */
static UINT32 Testcase(VOID)
{
    pthread_mutex_t badMux = { 0xBADC0DE5u };
    pthread_mutex_t mux;
    pthread_mutexattr_t attr;
    struct timespec tsFuture = {0};
    struct timespec tsPast = {0};
    struct timespec now = {0};
    INT32 ret;

    (VOID)clock_gettime(CLOCK_REALTIME, &now);
    tsFuture.tv_sec = now.tv_sec + 2; /* 2: seconds ahead */
    tsFuture.tv_nsec = now.tv_nsec;
    ret = pthread_mutex_timedlock(&badMux, &tsFuture);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    ret = pthread_mutexattr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);
    ret = pthread_mutex_init(&mux, &attr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    ret = pthread_mutex_timedlock(&mux, &tsFuture);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_mutex_timedlock(&mux, &tsFuture);
    ICUNIT_GOTO_EQUAL(ret, EDEADLK, ret, EXIT);

    ret = pthread_mutex_unlock(&mux);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    (VOID)memset_s(&now, sizeof(now), 0, sizeof(now));
    (VOID)clock_gettime(CLOCK_REALTIME, &now);
    (VOID)memset_s(&tsPast, sizeof(tsPast), 0, sizeof(tsPast));
    tsPast.tv_sec = now.tv_sec;
    tsPast.tv_nsec = 0;
    if (now.tv_nsec == 0) {
        tsPast.tv_sec = now.tv_sec - 1;
    }
    ret = pthread_mutex_timedlock(&mux, &tsPast);
    ICUNIT_GOTO_EQUAL(ret, ETIMEDOUT, ret, EXIT);
    ret = pthread_mutex_unlock(&mux);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_mutex_destroy(&mux);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);
    ret = pthread_mutexattr_destroy(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
EXIT:
    (VOID)pthread_mutex_unlock(&mux);
    (VOID)pthread_mutex_destroy(&mux);
EXIT_ATTR:
    (VOID)pthread_mutexattr_destroy(&attr);
    return LOS_NOK;
}

VOID ItPosixMux089(VOID)
{
    TEST_ADD_CASE("ItPosixMux089", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
