/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* posix/rwlock_dtfuzz.c -- POSIX 读写锁 1 目标（移植 pthread_rwlock_rd_wr_try_unlock）。
 * 字节选择 rd/tryrd/wr/trywr 操作；init/attr 族覆盖。旧用例的多线程
 * 竞争段（6 tick 延时）归后续多任务批次。 */

/* POSIX 目标依赖 musl+POSIX 适配面（LOSCFG_POSIX_API，WS63/hi3322=y）；
 * newlib kernel-only 板（qemu：libc.a 无 pthread 符号）不编译本组目标，
 * 同标准套件 TEST_ICUNIT_POSIX 的排除口径（见 testsuites/BUILD.gn 注释）。 */
#ifdef LOSCFG_POSIX_API
#include "dtfuzz.h"
#include "osTest.h"
#include <pthread.h>

static int PosixRwlockOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) { return 0; }
    pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
    switch (data[0] % 4) {
        case 0:
            if (pthread_rwlock_rdlock(&rw) == 0) { (VOID)pthread_rwlock_unlock(&rw); }
            break;
        case 1:
            if (pthread_rwlock_tryrdlock(&rw) == 0) { (VOID)pthread_rwlock_unlock(&rw); }
            break;
        case 2:
            if (pthread_rwlock_wrlock(&rw) == 0) { (VOID)pthread_rwlock_unlock(&rw); }
            break;
        case 3:
            if (pthread_rwlock_trywrlock(&rw) == 0) { (VOID)pthread_rwlock_unlock(&rw); }
            break;
        default:
            break;
    }
    (VOID)pthread_rwlock_destroy(&rw);
    pthread_rwlock_t rw3;
    if (pthread_rwlock_init(&rw3, NULL) == 0) {
        if (pthread_rwlock_rdlock(&rw3) == 0) { (VOID)pthread_rwlock_unlock(&rw3); }
        (VOID)pthread_rwlock_destroy(&rw3);
    }
    pthread_rwlockattr_t ra;
    if (pthread_rwlockattr_init(&ra) == 0) {
        int ps = 0;
        (VOID)pthread_rwlockattr_setpshared(&ra, PTHREAD_PROCESS_PRIVATE);
        (VOID)pthread_rwlockattr_getpshared(&ra, &ps);
        (VOID)pthread_rwlockattr_destroy(&ra);
    }
    return 0;
}
static const UINT8 kPosixRwlockSeed[] = { 0x00 };
static const DtfuzzTarget kPosixRwlock = {
    "posix_rwlock", PosixRwlockOneInput, kPosixRwlockSeed, sizeof(kPosixRwlockSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixRwlock, "ItDtfuzzPosixRwlock", kPosixRwlock, TEST_LIB, TEST_FN_COMPAT_POSIX)

VOID ItSuiteDtfuzzPosixRwlock(VOID)
{
    ItDtfuzzPosixRwlock();
}
#endif /* LOSCFG_POSIX_API */
