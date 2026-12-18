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

/* 用例简要描述: 线程命名：设置后回读一致，超长名称与过小缓冲返回 ERANGE */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include "It_posix_pthread.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

#define PTHREAD047_SPIN 100U
#define PTHREAD047_NAME "ext047"

#define PTHREAD047_NAME_MAX 20
#define PTHREAD047_BUF_SIZE 32

static volatile INT32 g_pthread047State = 0;
static volatile INT32 g_pthread047Release = 0;

static VOID *Pthread047Child(VOID *arg)
{
    (VOID)arg;
    g_pthread047State = 1;
    while (g_pthread047Release == 0) {
        (VOID)LOS_TaskDelay(1);
    }
    return NULL;
}

static BOOL Pthread047ChildRunning(VOID)
{
    UINT32 spin;

    for (spin = 0; spin < PTHREAD047_SPIN; spin++) {
        if (g_pthread047State == 1) {
            break;
        }
        (VOID)LOS_TaskDelay(1);
    }
    return (g_pthread047State == 1) ? TRUE : FALSE;
}

static UINT32 Testcase(VOID)
{

    static const CHAR longName[PTHREAD047_NAME_MAX + 1] =
        "xxxxxxxxxxxxxxxxxxxx";

    static const CHAR maxName[PTHREAD047_NAME_MAX] =
        "xxxxxxxxxxxxxxxxxxx";
    pthread_t thread;
    CHAR buf[PTHREAD047_BUF_SIZE];
    INT32 ret;

    g_pthread047State = 0;
    g_pthread047Release = 0;
    ret = pthread_create(&thread, NULL, Pthread047Child, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    if (Pthread047ChildRunning() != TRUE) {
        goto EXIT;
    }

    ret = pthread_setname_np(thread, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_setname_np(thread, longName);
    ICUNIT_GOTO_EQUAL(ret, ERANGE, ret, EXIT);

    ret = pthread_getname_np(thread, NULL, PTHREAD047_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_setname_np((pthread_t)-1, PTHREAD047_NAME);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_getname_np((pthread_t)-1, buf, PTHREAD047_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_setname_np(thread, PTHREAD047_NAME);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_getname_np(thread, buf, PTHREAD047_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(strcmp(buf, PTHREAD047_NAME), 0, buf[0], EXIT);

    ret = pthread_getname_np(thread, buf, (size_t)strlen(PTHREAD047_NAME));
    ICUNIT_GOTO_EQUAL(ret, ERANGE, ret, EXIT);

    ret = pthread_getname_np(thread, buf, (size_t)strlen(PTHREAD047_NAME) + 1U);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_setname_np(thread, maxName);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    g_pthread047Release = 1;
    ret = pthread_join(thread, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
}

VOID ItPosixPthread047(VOID)
{
    TEST_ADD_CASE("ItPosixPthread047", Testcase, TEST_LIB, TEST_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
