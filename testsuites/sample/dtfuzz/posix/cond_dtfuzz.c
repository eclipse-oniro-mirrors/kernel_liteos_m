/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* posix/cond_dtfuzz.c -- POSIX 条件变量 1 目标（移植 pthread_cond_timedwait_signal_broadcast）。
 * timedwait 超时=当前时刻+亚毫秒（立即 ETIMEDOUT，不睡眠）；condattr 族全覆盖。 */

/* POSIX 目标依赖 musl+POSIX 适配面（LOSCFG_POSIX_API，WS63/hi3322=y）；
 * newlib kernel-only 板（qemu：libc.a 无 pthread 符号）不编译本组目标，
 * 同标准套件 TEST_ICUNIT_POSIX 的排除口径（见 testsuites/BUILD.gn 注释）。 */
#ifdef LOSCFG_POSIX_API
#include "dtfuzz.h"
#include "osTest.h"
#include <pthread.h>
#include <time.h>

static int PosixCondOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
    pthread_cond_t c = PTHREAD_COND_INITIALIZER;
    struct timespec ts;
    (VOID)pthread_mutex_lock(&m);
    (VOID)clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += (long)(DtfuzzRdU32(data, size, 0) % 1000);
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec++;
        ts.tv_nsec -= 1000000000L;
    }
    (VOID)pthread_cond_timedwait(&c, &m, &ts);
    (VOID)pthread_mutex_unlock(&m);
    (VOID)pthread_cond_signal(&c);
    (VOID)pthread_cond_broadcast(&c);
    (VOID)pthread_cond_destroy(&c);
    (VOID)pthread_mutex_destroy(&m);
    pthread_condattr_t ca;
    if (pthread_condattr_init(&ca) == 0) {
        clockid_t ck = 0;
        int ps = 0;
        (VOID)pthread_condattr_setclock(&ca, CLOCK_MONOTONIC);
        (VOID)pthread_condattr_getclock(&ca, &ck);
        (VOID)pthread_condattr_setpshared(&ca, PTHREAD_PROCESS_PRIVATE);
        (VOID)pthread_condattr_getpshared(&ca, &ps);
        (VOID)pthread_condattr_destroy(&ca);
    }
    return 0;
}
static const UINT8 kPosixCondSeed[] = { 0x00, 0, 0, 0 };
static const DtfuzzTarget kPosixCond = {
    "posix_cond", PosixCondOneInput, kPosixCondSeed, sizeof(kPosixCondSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixCond, "ItDtfuzzPosixCond", kPosixCond, TEST_LIB, TEST_FN_COMPAT_POSIX)

VOID ItSuiteDtfuzzPosixCond(VOID)
{
    ItDtfuzzPosixCond();
}
#endif /* LOSCFG_POSIX_API */
