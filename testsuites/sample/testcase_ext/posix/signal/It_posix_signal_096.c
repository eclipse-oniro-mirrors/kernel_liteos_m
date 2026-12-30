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


#include "It_posix_signal.h"

static VOID Sig096Handler(INT32 sig)
{
    (VOID)sig;
}

/* Summary: signal/SIGNAL_SUPPORT_MAX(999); expects OK/(UINTPTR)SIG_ERR/-1/..., errno=EINVAL. */
static UINT32 Testcase(VOID)
{
    struct sigaction act = {0};
    struct sigaction old = {0};
    VOID (*prev)(INT32) = NULL;
    INT32 ret;

    errno = 0;
    prev = signal(999, Sig096Handler); /* 999: > LOS_SIGNAL_SUPPORT_MAX(31) */
    ICUNIT_ASSERT_EQUAL((UINTPTR)prev, (UINTPTR)SIG_ERR, (UINTPTR)prev);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    act.sa_handler = Sig096Handler;
    errno = 0;
    ret = sigaction(999, &act, NULL); /* 999: invalid signo */
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    prev = signal(SIGUSR2, Sig096Handler);
    ICUNIT_ASSERT_NOT_EQUAL((UINTPTR)prev, (UINTPTR)SIG_ERR, (UINTPTR)prev);
    (VOID)memset_s(&old, sizeof(old), 0, sizeof(old));
    ret = sigaction(SIGUSR2, NULL, &old);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL((UINTPTR)old.sa_handler, (UINTPTR)Sig096Handler, (UINTPTR)old.sa_handler);

    errno = 0;
    ret = sigprocmask(999, NULL, NULL); /* 999: invalid how */
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    return LOS_OK;
}

VOID ItPosixSignal096(VOID)
{
    TEST_ADD_CASE("ItPosixSignal096", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
