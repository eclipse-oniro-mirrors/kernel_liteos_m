/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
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
