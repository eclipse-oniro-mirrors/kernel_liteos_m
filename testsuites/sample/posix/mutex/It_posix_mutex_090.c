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

/* 用例简要描述: mutex priority-ceiling attribute: set/get round trip and range check */

#include "It_posix_mutex.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

#define MUTEX090_CEILING_1 5
#define MUTEX090_CEILING_2 6

static UINT32 Testcase(VOID)
{
    pthread_mutexattr_t attr;
    pthread_mutex_t mutex;
    INT32 ceiling = -1;
    INT32 oldCeiling = -1;
    INT32 ret;

    ret = pthread_mutexattr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_mutexattr_setprioceiling(&attr, MUTEX090_CEILING_1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);
    ret = pthread_mutexattr_getprioceiling(&attr, &ceiling);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);
    ICUNIT_GOTO_EQUAL(ceiling, MUTEX090_CEILING_1, ceiling, EXIT_ATTR);

    ret = pthread_mutexattr_setprioceiling(&attr, -1);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_ATTR);
    ret = pthread_mutexattr_setprioceiling(&attr, LOS_TASK_PRIORITY_LOWEST + 1);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_ATTR);
    ret = pthread_mutexattr_setprioceiling(NULL, MUTEX090_CEILING_1);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_ATTR);
    ret = pthread_mutexattr_getprioceiling(NULL, &ceiling);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_ATTR);
    ret = pthread_mutexattr_getprioceiling(&attr, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    ret = pthread_mutex_init(&mutex, &attr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    ceiling = -1;
    ret = pthread_mutex_getprioceiling(&mutex, &ceiling);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);
    ICUNIT_GOTO_EQUAL(ceiling, MUTEX090_CEILING_1, ceiling, EXIT_MUTEX);
    ret = pthread_mutex_getprioceiling(NULL, &ceiling);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_MUTEX);
    ret = pthread_mutex_getprioceiling(&mutex, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_MUTEX);

    ret = pthread_mutex_setprioceiling(&mutex, MUTEX090_CEILING_2, &oldCeiling);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);
    ICUNIT_GOTO_EQUAL(oldCeiling, MUTEX090_CEILING_1, oldCeiling, EXIT_MUTEX);
    ceiling = -1;
    ret = pthread_mutex_getprioceiling(&mutex, &ceiling);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);
    ICUNIT_GOTO_EQUAL(ceiling, MUTEX090_CEILING_2, ceiling, EXIT_MUTEX);

    ret = pthread_mutex_setprioceiling(&mutex, LOS_TASK_PRIORITY_LOWEST + 1, &oldCeiling);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_MUTEX);
    ret = pthread_mutex_setprioceiling(NULL, MUTEX090_CEILING_1, &oldCeiling);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT_MUTEX);

    ret = pthread_mutex_lock(&mutex);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);
    ret = pthread_mutex_unlock(&mutex);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_MUTEX);

EXIT_MUTEX:
    ret = pthread_mutex_destroy(&mutex);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
EXIT_ATTR:
    ret = pthread_mutexattr_destroy(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
}

VOID ItPosixMutex090(VOID)
{
    TEST_ADD_CASE("ItPosixMutex090", Testcase, TEST_LIB, TEST_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
