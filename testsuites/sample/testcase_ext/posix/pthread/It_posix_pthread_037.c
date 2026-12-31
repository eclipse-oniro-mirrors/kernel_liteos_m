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


#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#include "It_posix_pthread.h"

static pthread_once_t g_pthread037Once = 0;
static pthread_key_t g_pthread037Key = 0;

static VOID Pthread037OnceRoutine(VOID)
{
}

/* Summary: pthread_setschedparam and pthread_setschedprio on a non-pthread task; expects the documented errors. */
static UINT32 Testcase(VOID)
{
    pthread_t self = pthread_self();
    struct sched_param sp = {0};
    CHAR nameBuf[16] = {0}; /* 16: task name buffer */
    INT32 ret;
    VOID *specific = NULL;

    sp.sched_priority = LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO;

    /* 1. pthread_setschedparam(:278) */
    ret = pthread_setschedparam(self, SCHED_RR, &sp);
    ICUNIT_ASSERT_EQUAL(ret, ESRCH, ret);

    /* 2. pthread_setschedprio(:302) */
    ret = pthread_setschedprio(self, LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO);
    ICUNIT_ASSERT_EQUAL(ret, ESRCH, ret);

    ret = pthread_once(&g_pthread037Once, Pthread037OnceRoutine);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    ret = pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    ret = pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, NULL);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    /* 6. pthread_cancel(:468) */
    ret = pthread_cancel(self);
    ICUNIT_ASSERT_EQUAL(ret, ESRCH, ret);

    /* 7. pthread_detach(:538) */
    ret = pthread_detach(self);
    ICUNIT_ASSERT_EQUAL(ret, ESRCH, ret);

    /* 8. pthread_setname_np(:604) */
    ret = pthread_setname_np(self, "tcases037");
    ICUNIT_ASSERT_EQUAL(ret, ESRCH, ret);

    /* 9. pthread_getname_np(:641) */
    ret = pthread_getname_np(self, nameBuf, sizeof(nameBuf));
    ICUNIT_ASSERT_EQUAL(ret, ESRCH, ret);

    ret = pthread_key_create(&g_pthread037Key, NULL);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    ret = pthread_key_delete(g_pthread037Key);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    ret = pthread_setspecific(g_pthread037Key, (const VOID *)&ret);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    specific = pthread_getspecific(g_pthread037Key);
    ICUNIT_ASSERT_EQUAL((UINTPTR)specific, (UINTPTR)NULL, (UINTPTR)specific);

    ret = pthread_cancel((pthread_t)(LOSCFG_BASE_CORE_TSK_LIMIT + 1));
    ICUNIT_ASSERT_EQUAL(ret, ESRCH, ret);

    return LOS_OK;
}

VOID ItPosixPthread037(VOID)
{
    TEST_ADD_CASE("ItPosixPthread037", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
