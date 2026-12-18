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

/* 用例简要描述: 线程属性扩展：作用域（PROCESS 返回 ENOTSUP）、CPU 亲和性与栈地址回读 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include "It_posix_pthread.h"

extern int pthread_attr_setstackaddr(pthread_attr_t *attr, void *stackAddr);
extern int pthread_attr_getstackaddr(const pthread_attr_t *attr, void **stackAddr);
#include <sched.h>
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

#define PTHREAD051_SCOPE_UNKNOWN 99

static UINT8 g_pthread051Stack[8] __attribute__((aligned(8)));

static UINT32 Testcase(VOID)
{
    pthread_attr_t attr;
    cpu_set_t set;
    VOID *stackAddr = NULL;
    size_t stackSize = 0;
    INT32 scope = -1;
    INT32 ret;

    ret = pthread_attr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_setscope(&attr, PTHREAD_SCOPE_PROCESS);
    ICUNIT_GOTO_EQUAL(ret, ENOTSUP, ret, EXIT);
    ret = pthread_attr_setscope(&attr, PTHREAD051_SCOPE_UNKNOWN);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_setscope(&attr, PTHREAD_SCOPE_SYSTEM);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_getscope(&attr, &scope);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(scope, PTHREAD_SCOPE_SYSTEM, scope, EXIT);
    ret = pthread_attr_setscope(NULL, PTHREAD_SCOPE_SYSTEM);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getscope(NULL, &scope);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getscope(&attr, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    CPU_ZERO(&set);
    CPU_SET(0, &set);
    ret = pthread_attr_setaffinity_np(&attr, sizeof(cpu_set_t), &set);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    CPU_ZERO(&set);
    ret = pthread_attr_getaffinity_np(&attr, sizeof(cpu_set_t), &set);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_setaffinity_np(NULL, sizeof(cpu_set_t), NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_getaffinity_np(NULL, 0U, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_attr_getstackaddr(&attr, &stackAddr);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_setstackaddr(&attr, (VOID *)g_pthread051Stack);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    stackAddr = NULL;
    ret = pthread_attr_getstackaddr(&attr, &stackAddr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)stackAddr, (UINTPTR)g_pthread051Stack, (UINTPTR)stackAddr, EXIT);
    ret = pthread_attr_setstackaddr(NULL, (VOID *)g_pthread051Stack);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getstackaddr(&attr, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_attr_setstack(&attr, (VOID *)g_pthread051Stack, (size_t)PTHREAD_STACK_MIN);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    stackAddr = NULL;
    stackSize = 0;
    ret = pthread_attr_getstack(&attr, &stackAddr, &stackSize);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((UINTPTR)stackAddr, (UINTPTR)g_pthread051Stack, (UINTPTR)stackAddr, EXIT);
    ICUNIT_GOTO_EQUAL(stackSize, (size_t)PTHREAD_STACK_MIN, (INT32)stackSize, EXIT);

    ret = pthread_attr_setstack(&attr, NULL, (size_t)PTHREAD_STACK_MIN);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_setstack(&attr, (VOID *)g_pthread051Stack, (size_t)PTHREAD_STACK_MIN - 1U);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_setstack(NULL, (VOID *)g_pthread051Stack, (size_t)PTHREAD_STACK_MIN);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getstack(NULL, &stackAddr, &stackSize);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getstack(&attr, NULL, &stackSize);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getstack(&attr, &stackAddr, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_attr_destroy(&attr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_init(&attr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_getstack(&attr, &stackAddr, &stackSize);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

EXIT:
    ret = pthread_attr_destroy(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
}

VOID ItPosixPthread051(VOID)
{
    TEST_ADD_CASE("ItPosixPthread051", Testcase, TEST_LIB, TEST_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
