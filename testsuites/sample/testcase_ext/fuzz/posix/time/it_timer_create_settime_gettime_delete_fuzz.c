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

/* ItFuzzPosixTimer: timer_create/settime/gettime/delete */
/* DTFuzz: mutate target API params, pre-create resource, cleanup */

#include "it_posix_time_fuzz.h"

static void *FzPosixThreadEntry(void *arg) __attribute__((unused));
static void *FzPosixThreadEntry(void *arg) { (VOID)arg; return NULL; }
static void FzTimerCb(union sigval v) { (VOID)v; }

/* Summary: timer_create/timer_settime/timer_gettime(CLOCK_REALTIME); expects the calls to behave as documented. */
static UINT32 TestCase(VOID)
{
    INIT_FuzzEnvironment();

    timer_t tid; struct sigevent sev; struct itimerspec its = {0};
    for (int i = 0; i < CYCLE_TOTAL_TIMES; i++) {
        FuzzWatchdogFeed(); FuzzHeartbeat(i);
        /* liteos porting: timer_create requires CLOCK_REALTIME + SIGEV_THREAD */
        (VOID)memset_s(&sev, sizeof(sev), 0, sizeof(sev));
        sev.sigev_notify = SIGEV_THREAD; sev.sigev_signo = 0;
        sev.sigev_value.sival_ptr = NULL;
        sev.sigev_notify_function = FzTimerCb; sev.sigev_notify_attributes = NULL;
        if (timer_create(CLOCK_REALTIME, &sev, &tid) == 0) {
            its.it_value.tv_nsec = 1000000;
            (VOID)timer_settime(tid, 0, &its, NULL); (VOID)timer_gettime(tid, &its);
            (VOID)timer_getoverrun(tid); (VOID)timer_delete(tid);
        }
    }
    DT_Clear(g_element);
    CLEAR_FuzzEnvironment();
    return 0;
}

VOID ItFuzzPosixTimer(VOID)
{
    TEST_ADD_CASE("ItFuzzPosixTimer", TestCase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
