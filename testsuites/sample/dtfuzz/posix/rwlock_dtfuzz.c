/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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
