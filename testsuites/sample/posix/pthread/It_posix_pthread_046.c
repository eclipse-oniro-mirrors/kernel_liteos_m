/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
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

/* 用例简要描述: 线程 ID 比较：相同线程非 0，不同线程为 0 */

#include "It_posix_pthread.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

#define PTHREAD046_SPIN 100U

static volatile INT32 g_pthread046State = 0;
static volatile INT32 g_pthread046Release = 0;

static VOID *Pthread046Child(VOID *arg)
{
    (VOID)arg;
    g_pthread046State = 1;
    while (g_pthread046Release == 0) {
        (VOID)LOS_TaskDelay(1);
    }
    return NULL;
}

static UINT32 Testcase(VOID)
{
    pthread_t thread;
    pthread_t self;
    INT32 ret;

    self = (pthread_t)LOS_CurTaskIDGet();
    ret = pthread_equal(self, self);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    g_pthread046State = 0;
    g_pthread046Release = 0;
    ret = pthread_create(&thread, NULL, Pthread046Child, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_equal(thread, thread);
    ICUNIT_GOTO_NOT_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_equal(self, thread);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_equal(thread, self);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_equal(thread, (pthread_t)-1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_equal((pthread_t)-1, thread);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    g_pthread046Release = 1;
    ret = pthread_join(thread, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
}

VOID ItPosixPthread046(VOID)
{
    TEST_ADD_CASE("ItPosixPthread046", Testcase, TEST_LIB, TEST_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
