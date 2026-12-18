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
