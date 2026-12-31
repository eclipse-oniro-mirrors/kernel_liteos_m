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
#include "pthread.h"
#include <errno.h>

/* Summary: pthread_condattr_init/pthread_mutex_init/pthread_condattr_setclock(&cattr); expects OK/ENOTSUP/ETIMEDOUT. */
static UINT32 Testcase(VOID)
{
    pthread_cond_t cond;
    pthread_mutex_t mux;
    pthread_condattr_t cattr;
    struct timespec ts = {0};
    struct timespec now = {0};
    INT32 ret;

    ret = pthread_condattr_init(&cattr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CATTR);

    ret = pthread_mutex_init(&mux, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CATTR);

    ret = pthread_condattr_setclock(&cattr, CLOCK_PROCESS_CPUTIME_ID);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUX);
    ret = pthread_condattr_setclock(&cattr, CLOCK_THREAD_CPUTIME_ID);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUX);

    ret = pthread_cond_init(&cond, &cattr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUX);

    ret = pthread_mutex_lock(&mux);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CLEAN);

    (VOID)clock_gettime(CLOCK_REALTIME, &now);
    ts.tv_sec = now.tv_sec + 1; /* 1: seconds ahead */
    ts.tv_nsec = now.tv_nsec;

    ret = pthread_cond_timedwait(&cond, &mux, &ts);
    ICUNIT_GOTO_EQUAL(ret, ENOTSUP, ret, EXIT_UNLOCK);

    ret = pthread_mutex_unlock(&mux);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    (VOID)pthread_cond_destroy(&cond);
    (VOID)memset(&cond, 0, sizeof(cond));

    ret = pthread_cond_init(&cond, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUX);

    ret = pthread_mutex_lock(&mux);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CLEAN);

    ts.tv_sec = now.tv_sec - 1; /* 1: seconds behind (already expired) */
    ts.tv_nsec = now.tv_nsec;
    ret = pthread_cond_timedwait(&cond, &mux, &ts);
    ICUNIT_GOTO_EQUAL(ret, ETIMEDOUT, ret, EXIT_CLEAN);

    ret = pthread_mutex_unlock(&mux);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CLEAN);

EXIT_CLEAN:
    (VOID)pthread_condattr_destroy(&cattr);
    (VOID)pthread_cond_destroy(&cond);
    (VOID)pthread_mutex_destroy(&mux);
    return LOS_OK;
EXIT_UNLOCK:
    (VOID)pthread_mutex_unlock(&mux);
EXIT:
    (VOID)pthread_condattr_destroy(&cattr);
    (VOID)pthread_cond_destroy(&cond);
    (VOID)pthread_mutex_destroy(&mux);
    return LOS_NOK;
EXIT_MUX:
    (VOID)pthread_condattr_destroy(&cattr);
    (VOID)pthread_mutex_destroy(&mux);
    return LOS_NOK;
EXIT_CATTR:
    (VOID)pthread_condattr_destroy(&cattr);
    return LOS_NOK;
}

/**
 * @ingroup TEST_FN_COMPAT_POSIX
 * @par TestCase_Number
 * ItPosixTime048
 * @par TestCase_TestCase_Type
 * Function test
 * @brief CPU-time clock on a condition variable timeout is rejected deterministically
 * @par TestCase_Pretreatment_Condition
 * none
 * @par TestCase_Test_Steps
 * step1: setclock(PROCESS_CPUTIME_ID/THREAD_CPUTIME_ID) on a condattr and init the cond.
 * step2: pthread_cond_timedwait(now+1s) on the CPU-time cond.
 * step3: pthread_cond_timedwait(already expired) on a default (REALTIME) cond as control.
 * @par TestCase_Expected_Result
 * 1. setclock accepts both CPU-time clocks (whitelist today; tripwire for a future
 *    tighter check that must flip this to EINVAL).
 * 2. timedwait returns ENOTSUP immediately instead of computing the timeout from
 *    stale stack garbage (0/ETIMEDOUT/EINVAL/arbitrary-long sleep before the fix).
 * 3. the REALTIME control returns ETIMEDOUT, attributing the ENOTSUP to the clock
 *    chain rather than the cond framework.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * Guards the fix in time_internal.h OsGetTickTimeFromNow: clock_gettime failure
 * now propagates its errno instead of being ignored.
 */
VOID ItPosixTime048(VOID)
{
    TEST_ADD_CASE("ItPosixTime048", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
