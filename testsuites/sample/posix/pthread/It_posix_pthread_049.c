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

/* 用例简要描述: 条件变量等待与单播唤醒：等待者被 signal 唤醒后重新持有互斥锁 */

#include "It_posix_pthread.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

#define PTHREAD049_SPIN 100U

static pthread_cond_t g_pthread049Cond = PTHREAD_COND_INITIALIZER;
static pthread_mutex_t g_pthread049Mutex;
static volatile INT32 g_pthread049Waiting = 0;
static volatile INT32 g_pthread049Done = 0;
static volatile INT32 g_pthread049WaitRet = -1;

static VOID *Pthread049Child(VOID *arg)
{
    INT32 ret;

    (VOID)arg;
    ret = pthread_mutex_lock(&g_pthread049Mutex);
    if (ret != 0) {
        g_pthread049WaitRet = ret;
        g_pthread049Done = 1;
        return NULL;
    }
    g_pthread049Waiting = 1;
    g_pthread049WaitRet = pthread_cond_wait(&g_pthread049Cond, &g_pthread049Mutex);
    (VOID)pthread_mutex_unlock(&g_pthread049Mutex);
    g_pthread049Done = 1;
    return NULL;
}

static UINT32 Testcase(VOID)
{
    pthread_t thread;
    UINT32 spin;
    INT32 ret;
    BOOL created = FALSE;

    ret = pthread_cond_signal(NULL);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);
    ret = pthread_cond_wait(NULL, NULL);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    ret = pthread_mutex_init(&g_pthread049Mutex, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_cond_wait(NULL, &g_pthread049Mutex);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_cond_wait(&g_pthread049Cond, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_cond_signal(&g_pthread049Cond);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    g_pthread049Waiting = 0;
    g_pthread049Done = 0;
    g_pthread049WaitRet = -1;
    ret = pthread_create(&thread, NULL, Pthread049Child, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    created = TRUE;

    for (spin = 0; spin < PTHREAD049_SPIN; spin++) {
        if (g_pthread049Waiting == 1) {
            break;
        }
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_pthread049Waiting, 1, g_pthread049Waiting, EXIT);

    ret = pthread_mutex_lock(&g_pthread049Mutex);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_mutex_unlock(&g_pthread049Mutex);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_cond_signal(&g_pthread049Cond);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    for (spin = 0; spin < PTHREAD049_SPIN; spin++) {
        if (g_pthread049Done == 1) {
            break;
        }
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_pthread049Done, 1, g_pthread049Done, EXIT);
    ICUNIT_GOTO_EQUAL(g_pthread049WaitRet, 0, g_pthread049WaitRet, EXIT);

EXIT:

    (VOID)pthread_cond_broadcast(&g_pthread049Cond);
    if ((created == TRUE) && (g_pthread049Done == 0)) {
        for (spin = 0; spin < PTHREAD049_SPIN; spin++) {
            (VOID)pthread_cond_signal(&g_pthread049Cond);
            if (g_pthread049Done == 1) {
                break;
            }
            (VOID)LOS_TaskDelay(1);
        }
    }
    if (created == TRUE) {
        (VOID)pthread_join(thread, NULL);
    }
    (VOID)pthread_cond_destroy(&g_pthread049Cond);
    (VOID)pthread_mutex_destroy(&g_pthread049Mutex);
    return LOS_OK;
}

VOID ItPosixPthread049(VOID)
{
    TEST_ADD_CASE("ItPosixPthread049", Testcase, TEST_LIB, TEST_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
