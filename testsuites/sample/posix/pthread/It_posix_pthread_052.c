/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "It_posix_pthread.h"

#if (LOSCFG_TEST_BOX_USR_EXT == 1)

/* 用例简要描述: pthread_cond 动态初始化/销毁经 syscall 完成，非法时钟属性与空指针被拒绝 */

static UINT32 Pthread052Case(VOID)
{
    pthread_cond_t cond;
    pthread_condattr_t attr;
    pthread_cond_t staticCond = PTHREAD_COND_INITIALIZER;
    int ret;

    ret = pthread_cond_init(&cond, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_cond_destroy(&cond);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_condattr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_cond_init(&cond, &attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_cond_destroy(&cond);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_condattr_setclock(&attr, (clockid_t)0x1000);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);
    attr.clock = (clockid_t)0x1000;
    ret = pthread_cond_init(&cond, &attr);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    ret = pthread_cond_destroy(NULL);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);
    ret = pthread_cond_init(&cond, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_cond_destroy(&cond);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_cond_destroy(&staticCond);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
}

VOID ItPosixPthread052(VOID)
{
    TEST_ADD_CASE("ItPosixPthread052", Pthread052Case, TEST_LIB, TEST_POSIX, TEST_LEVEL2, TEST_FUNCTION);
}
#endif
