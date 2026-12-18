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

/* posix/time_dtfuzz.c -- POSIX 时间/调度/定时器 4 目标（1:1 移植 sample/fuzz/posix/time）。
 * clock_settime 偏移字节驱动；nanosleep 睡眠档降预算；timer_create 仅
 * CLOCK_REALTIME+SIGEV_THREAD（porting 约束，MONOTONIC/SIGEV_NONE → EINVAL）。 */

/* _GNU_SOURCE 须先于一切系统头（CPU_* 宏门控，同旧套件惯例） */
/* POSIX 目标依赖 musl+POSIX 适配面（LOSCFG_POSIX_API，WS63/hi3322=y）；
 * newlib kernel-only 板（qemu：libc.a 无 pthread 符号）不编译本组目标，
 * 同标准套件 TEST_ICUNIT_POSIX 的排除口径（见 testsuites/BUILD.gn 注释）。 */
#ifdef LOSCFG_POSIX_API
#define _GNU_SOURCE 1
#include "dtfuzz.h"
#include "osTest.h"
#include <time.h>
#include <sched.h>
#include <signal.h>
#include <string.h>

/* ---- clock_gettime_settime_getres ---- */
static int ClockOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    struct timespec ts;
    struct timespec res;
    (VOID)clock_gettime(CLOCK_REALTIME, &ts);
    (VOID)clock_gettime(CLOCK_MONOTONIC, &ts);
    (VOID)clock_getres(CLOCK_REALTIME, &res);
    ts.tv_sec += (time_t)(DtfuzzRdU32(data, size, 0) & 0xF);
    ts.tv_nsec = (long)(DtfuzzRdU32(data, size, 4) & 0xFFFFF);
    (VOID)clock_settime(CLOCK_REALTIME, &ts);
    return 0;
}
static const UINT8 kClockSeed[] = { 0x00, 0, 0, 0, 0x00, 0, 0, 0 };
static const DtfuzzTarget kClock = {
    "clock_family", ClockOneInput, kClockSeed, sizeof(kClockSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixClock, "ItDtfuzzPosixClock", kClock, TEST_LIB, TEST_FN_COMPAT_POSIX)

/* ---- nanosleep_clock_nanosleep: ≤2ms 睡眠档 ---- */
static int NanosleepOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = (long)(DtfuzzRdU32(data, size, 0) % 2000000);
    (VOID)nanosleep(&ts, NULL);
    (VOID)clock_nanosleep(CLOCK_MONOTONIC, 0, &ts, NULL);
    return 0;
}
static const UINT8 kNanosleepSeed[] = { 0x01, 0, 0, 0 };
static const DtfuzzTarget kNanosleep = {
    "nanosleep_family", NanosleepOneInput, kNanosleepSeed, sizeof(kNanosleepSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixSleep, "ItDtfuzzPosixSleep", kNanosleep, TEST_LIB, TEST_FN_COMPAT_POSIX)

/* ---- sched_yield_priority_affinity ---- */
static int SchedOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    (VOID)sched_yield();
    (VOID)sched_get_priority_max((INT32)(DtfuzzRdU32(data, size, 0) % 3));
    (VOID)sched_get_priority_min((INT32)(DtfuzzRdU32(data, size, 4) % 3));
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(0, &set);
    (VOID)sched_setaffinity(0, sizeof(set), &set);
    (VOID)sched_getaffinity(0, sizeof(set), &set);
    return 0;
}
static const UINT8 kSchedSeed[] = { 0x00, 0, 0, 0, 0x00, 0, 0, 0 };
static const DtfuzzTarget kSched = {
    "sched_family", SchedOneInput, kSchedSeed, sizeof(kSchedSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixSched, "ItDtfuzzPosixSched", kSched, TEST_LIB, TEST_FN_COMPAT_POSIX)

/* ---- timer_create_settime_gettime_delete ---- */
static void FzTimerCb(union sigval v) { (VOID)v; }
static int TimerOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    timer_t tid;
    struct sigevent sev;
    struct itimerspec its = {0};
    (VOID)memset(&sev, 0, sizeof(sev));
    sev.sigev_notify = SIGEV_THREAD;
    sev.sigev_signo = 0;
    sev.sigev_value.sival_ptr = NULL;
    sev.sigev_notify_function = FzTimerCb;
    sev.sigev_notify_attributes = NULL;
    if (timer_create(CLOCK_REALTIME, &sev, &tid) != 0) { return 0; }
    its.it_value.tv_sec = 0;
    its.it_value.tv_nsec = (long)(DtfuzzRdU32(data, size, 0) % 1000000) + 1000;
    (VOID)timer_settime(tid, 0, &its, NULL);
    (VOID)timer_gettime(tid, &its);
    (VOID)timer_getoverrun(tid);
    (VOID)timer_delete(tid);
    return 0;
}
static const UINT8 kTimerSeed[] = { 0x10, 0x27, 0, 0 };
static const DtfuzzTarget kTimer = {
    "posix_timer", TimerOneInput, kTimerSeed, sizeof(kTimerSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixTimer, "ItDtfuzzPosixTimer", kTimer, TEST_LIB, TEST_FN_COMPAT_POSIX)

VOID ItSuiteDtfuzzPosixTime(VOID)
{
    ItDtfuzzPosixClock();
    ItDtfuzzPosixSleep();
    ItDtfuzzPosixSched();
    ItDtfuzzPosixTimer();
}
#endif /* LOSCFG_POSIX_API */
