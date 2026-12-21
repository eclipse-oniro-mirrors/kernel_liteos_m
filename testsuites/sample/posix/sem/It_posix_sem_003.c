/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 * conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 *
 * THIS SOFTWARE IS PROVIDED BY COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* 用例简要描述: sem_timedwait times out with ETIMEDOUT and rejects invalid timespec */

#include "It_posix_sem.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

#define SEM003_WAIT_MSEC 20

static UINT32 Testcase(VOID)
{
    sem_t sem;
    struct timespec ts;
    INT32 ret;

    ret = sem_init(&sem, 0, 1);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    errno = 0;
    ret = sem_timedwait(&sem, NULL);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    (VOID)memset_s(&ts, sizeof(ts), 0, sizeof(ts));
    ts.tv_nsec = (long)SEM003_WAIT_MSEC * 1000000L;
    ret = sem_timedwait(&sem, &ts);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    errno = 0;
    ret = sem_timedwait(&sem, &ts);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ETIMEDOUT, errno, EXIT);

    ts.tv_sec = -1;
    ts.tv_nsec = 0;
    errno = 0;
    ret = sem_timedwait(&sem, &ts);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    ts.tv_sec = 0;
    ts.tv_nsec = -1;
    errno = 0;
    ret = sem_timedwait(&sem, &ts);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    ts.tv_nsec = 1000000000L;
    errno = 0;
    ret = sem_timedwait(&sem, &ts);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    errno = 0;
    ret = sem_timedwait(NULL, &ts);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    ret = sem_destroy(&sem);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;

EXIT:
    (VOID)sem_destroy(&sem);
    return LOS_NOK;
}

VOID ItPosixSem003(VOID)
{
    TEST_ADD_CASE("ItPosixSem003", Testcase, TEST_LIB, TEST_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
