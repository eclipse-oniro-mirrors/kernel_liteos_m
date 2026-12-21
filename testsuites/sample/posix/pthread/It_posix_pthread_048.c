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

/* 用例简要描述: 线程 CPU 亲和性：单核目标下设置/读取成功，线程继续运行 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include "It_posix_pthread.h"
#include <sched.h>
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

#define PTHREAD048_SPIN 100U

static volatile INT32 g_pthread048State = 0;
static volatile INT32 g_pthread048SetRet = -1;
static volatile INT32 g_pthread048GetRet = -1;

static VOID *Pthread048Child(VOID *arg)
{
    cpu_set_t set;
    pthread_t self = pthread_self();

    (VOID)arg;
    CPU_ZERO(&set);
    CPU_SET(0, &set);
    g_pthread048SetRet = pthread_setaffinity_np(self, sizeof(cpu_set_t), &set);

    CPU_ZERO(&set);
    g_pthread048GetRet = pthread_getaffinity_np(self, sizeof(cpu_set_t), &set);
    g_pthread048State = 1;
    return NULL;
}

static UINT32 Testcase(VOID)
{
    pthread_t thread;
    UINT32 spin;
    INT32 ret;

    g_pthread048State = 0;
    g_pthread048SetRet = -1;
    g_pthread048GetRet = -1;
    ret = pthread_create(&thread, NULL, Pthread048Child, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    for (spin = 0; spin < PTHREAD048_SPIN; spin++) {
        if (g_pthread048State == 1) {
            break;
        }
        (VOID)LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_pthread048State, 1, g_pthread048State, EXIT);
    ICUNIT_GOTO_EQUAL(g_pthread048SetRet, 0, g_pthread048SetRet, EXIT);
    ICUNIT_GOTO_EQUAL(g_pthread048GetRet, 0, g_pthread048GetRet, EXIT);

EXIT:
    ret = pthread_join(thread, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
}

VOID ItPosixPthread048(VOID)
{
    TEST_ADD_CASE("ItPosixPthread048", Testcase, TEST_LIB, TEST_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
