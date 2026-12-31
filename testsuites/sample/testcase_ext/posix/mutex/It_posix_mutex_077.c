/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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

#include "It_posix_mutex.h"

/* Summary: pthread_mutexattr_init/pthread_mutexattr_setprotocol; expects OK/EINVAL, ceiling=10. */
static UINT32 Testcase(void)
{
    pthread_mutex_t mux;
    pthread_mutexattr_t mattr;
    int ret;
    int oldCeiling, ceiling;

    ret = pthread_mutexattr_init(&mattr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_mutexattr_setprotocol(&mattr, PTHREAD_PRIO_PROTECT);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_mutexattr_setprioceiling(&mattr, 10);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_mutex_init(&mux, &mattr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    ret = pthread_mutex_getprioceiling(&mux, &ceiling);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);
    ICUNIT_GOTO_EQUAL(ceiling, 10, ceiling, EXIT_MUTEX);

    ret = pthread_mutex_setprioceiling(&mux, 5, &oldCeiling);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);
    ICUNIT_GOTO_EQUAL(oldCeiling, 10, oldCeiling, EXIT_MUTEX);

    ret = pthread_mutex_getprioceiling(&mux, &ceiling);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);
    ICUNIT_GOTO_EQUAL(ceiling, 5, ceiling, EXIT_MUTEX);

    ret = pthread_mutex_setprioceiling(NULL, 5, &oldCeiling);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_MUTEX);

    ret = pthread_mutex_setprioceiling(&mux, 99, &oldCeiling);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_MUTEX);

    ret = pthread_mutex_getprioceiling(NULL, &ceiling);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_MUTEX);

    ret = pthread_mutex_getprioceiling(&mux, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_MUTEX);

EXIT_MUTEX:
    pthread_mutex_destroy(&mux);
EXIT_ATTR:
    pthread_mutexattr_destroy(&mattr);
    return LOS_OK;
}

VOID ItPosixMux077(void)
{
    TEST_ADD_CASE("ItPosixMux077", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
