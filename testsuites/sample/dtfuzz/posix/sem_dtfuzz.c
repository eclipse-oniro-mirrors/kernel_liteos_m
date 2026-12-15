/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* posix/sem_dtfuzz.c -- POSIX 信号量 1 目标（移植 sem_init_trywait_post_timedwait_destroy）。
 * 初始值字节驱动；timedwait 用当前时刻（立即超时/成功，不睡眠）；
 * 低频段覆盖 sem_wait/getvalue + 命名信号量 open/close/unlink。 */

/* POSIX 目标依赖 musl+POSIX 适配面（LOSCFG_POSIX_API，WS63/hi3322=y）；
 * newlib kernel-only 板（qemu：libc.a 无 pthread 符号）不编译本组目标，
 * 同标准套件 TEST_ICUNIT_POSIX 的排除口径（见 testsuites/BUILD.gn 注释）。 */
#ifdef LOSCFG_POSIX_API
#include "dtfuzz.h"
#include "osTest.h"
#include <semaphore.h>
#include <fcntl.h>
#include <time.h>

static int PosixSemOneInput(const uint8_t *data, size_t size)
{
    if (size < 5) { return 0; }
    sem_t sem;
    if (sem_init(&sem, 0, DtfuzzRdU32(data, size, 0) & 1) != 0) { return 0; }
    (VOID)sem_trywait(&sem);
    (VOID)sem_post(&sem);
    struct timespec ts;
    (VOID)clock_gettime(CLOCK_REALTIME, &ts);
    (VOID)sem_timedwait(&sem, &ts);
    (VOID)sem_destroy(&sem);
    if (data[4] & 1) {
        sem_t s2;
        if (sem_init(&s2, 0, 1) == 0) {
            (VOID)sem_wait(&s2);
            int v = 0;
            (VOID)sem_getvalue(&s2, &v);
            (VOID)sem_destroy(&s2);
        }
        sem_t *so = sem_open("/fzso", O_CREAT, 0644, 1);
        if (so != SEM_FAILED) {
            (VOID)sem_trywait(so);
            (VOID)sem_post(so);
            (VOID)sem_close(so);
            (VOID)sem_unlink("/fzso");
        }
    }
    return 0;
}
static const UINT8 kPosixSemSeed[] = { 0x01, 0, 0, 0, 0x00 };
static const DtfuzzTarget kPosixSem = {
    "posix_sem", PosixSemOneInput, kPosixSemSeed, sizeof(kPosixSemSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixSem, "ItDtfuzzPosixSem", kPosixSem, TEST_LIB, TEST_FN_COMPAT_POSIX)

VOID ItSuiteDtfuzzPosixSem(VOID)
{
    ItDtfuzzPosixSem();
}
#endif /* LOSCFG_POSIX_API */
