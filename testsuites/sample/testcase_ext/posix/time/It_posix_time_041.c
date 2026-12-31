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

#define TIME041_CREATE_MAX  (LOSCFG_BASE_CORE_SWTMR_LIMIT + 1)

static VOID Time041Callback(union sigval v)
{
    (VOID)v;
}

/* Summary: timer_create/timer_delete(CLOCK_REALTIME); expects OK/-1, created!=0. */
static UINT32 Testcase(VOID)
{
    timer_t timers[TIME041_CREATE_MAX];
    struct sigevent evp = {0};
    INT32 created = 0;
    INT32 ret;
    INT32 i;

    for (i = 0; i < TIME041_CREATE_MAX; i++) {
        timers[i] = (timer_t)0;
    }
    evp.sigev_notify = SIGEV_THREAD;
    evp.sigev_notify_function = Time041Callback;

    for (i = 0; i < TIME041_CREATE_MAX; i++) {
        ret = timer_create(CLOCK_REALTIME, &evp, &timers[i]);
        if (ret != 0) {
            break;
        }
        created++;
    }
    ICUNIT_GOTO_NOT_EQUAL(created, 0, created, EXIT);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EAGAIN, errno, EXIT);

    for (i = 0; i < created; i++) {
        ret = timer_delete(timers[i]);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
        timers[i] = (timer_t)0;
    }
    created = 0;

    timer_t timerNew = (timer_t)0;
    ret = timer_create(CLOCK_REALTIME, &evp, &timerNew);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = timer_delete(timerNew);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    for (i = 0; i < created; i++) {
        if (timers[i] != (timer_t)0) {
            (VOID)timer_delete(timers[i]);
        }
    }
    return LOS_NOK;
}

VOID ItPosixTime041(VOID)
{
    TEST_ADD_CASE("ItPosixTime041", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
