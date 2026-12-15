/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* posix/mutex_dtfuzz.c -- POSIX 互斥锁 1 目标（移植 pthread_mutex_lock_unlock_trylock）。
 * attr type/protocol/prioceiling 字节驱动。不用 timedlock+setprioceiling
 * 组合（无竞争立即持锁 → 内部再 lock 卡死，旧套件教训）。 */

/* POSIX 目标依赖 musl+POSIX 适配面（LOSCFG_POSIX_API，WS63/hi3322=y）；
 * newlib kernel-only 板（qemu：libc.a 无 pthread 符号）不编译本组目标，
 * 同标准套件 TEST_ICUNIT_POSIX 的排除口径（见 testsuites/BUILD.gn 注释）。 */
#ifdef LOSCFG_POSIX_API
#include "dtfuzz.h"
#include "osTest.h"
#include <pthread.h>

static int PosixMutexOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
    if (pthread_mutex_lock(&m) == 0) { (VOID)pthread_mutex_unlock(&m); }
    if (pthread_mutex_trylock(&m) == 0) { (VOID)pthread_mutex_unlock(&m); }
    (VOID)pthread_mutex_destroy(&m);
    pthread_mutexattr_t ma;
    if (pthread_mutexattr_init(&ma) == 0) {
        int v = 0;
        (VOID)pthread_mutexattr_settype(&ma, (INT32)(DtfuzzRdU32(data, size, 0) % 3));
        (VOID)pthread_mutexattr_gettype(&ma, &v);
        (VOID)pthread_mutexattr_setprotocol(&ma, (INT32)(DtfuzzRdU32(data, size, 4) % 3));
        (VOID)pthread_mutexattr_getprotocol(&ma, &v);
        (VOID)pthread_mutexattr_setprioceiling(&ma, (INT32)(DtfuzzRdU32(data, size, 0) % 40));
        (VOID)pthread_mutexattr_getprioceiling(&ma, &v);
        (VOID)pthread_mutexattr_destroy(&ma);
    }
    return 0;
}
static const UINT8 kPosixMutexSeed[] = { 0x01, 0, 0, 0, 0x00, 0, 0, 0 };
static const DtfuzzTarget kPosixMutex = {
    "posix_mutex", PosixMutexOneInput, kPosixMutexSeed, sizeof(kPosixMutexSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixMutex, "ItDtfuzzPosixMutex", kPosixMutex, TEST_LIB, TEST_FN_COMPAT_POSIX)

VOID ItSuiteDtfuzzPosixMutex(VOID)
{
    ItDtfuzzPosixMutex();
}
#endif /* LOSCFG_POSIX_API */
