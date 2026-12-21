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

/* 用例简要描述: 线程属性回读：分离态/继承调度/调度策略/调度参数/栈大小设置后读取一致 */

#include "It_posix_pthread.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

#define PTHREAD050_PRIO      ((INT32)LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO + 1)
#define PTHREAD050_STACKSIZE (2U * (size_t)PTHREAD_STACK_MIN)

static UINT32 Testcase(VOID)
{
    pthread_attr_t attr;
    struct sched_param param;
    struct sched_param read;
    size_t stackSize = 0;
    INT32 value = -1;
    INT32 ret;

    ret = pthread_attr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_getdetachstate(&attr, &value);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(value, PTHREAD_CREATE_DETACHED, value, EXIT);
    ret = pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_getdetachstate(&attr, &value);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(value, PTHREAD_CREATE_JOINABLE, value, EXIT);

    ret = pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_getinheritsched(&attr, &value);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(value, PTHREAD_EXPLICIT_SCHED, value, EXIT);

    ret = pthread_attr_setschedpolicy(&attr, SCHED_FIFO);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_setschedpolicy(&attr, SCHED_RR);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_getschedpolicy(&attr, &value);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(value, SCHED_RR, value, EXIT);

    (VOID)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.sched_priority = PTHREAD050_PRIO;
    ret = pthread_attr_setschedparam(&attr, &param);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (VOID)memset_s(&read, sizeof(read), 0, sizeof(read));
    ret = pthread_attr_getschedparam(&attr, &read);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(read.sched_priority, PTHREAD050_PRIO, read.sched_priority, EXIT);

    ret = pthread_attr_setstacksize(&attr, PTHREAD050_STACKSIZE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_attr_getstacksize(&attr, &stackSize);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(stackSize, PTHREAD050_STACKSIZE, (INT32)stackSize, EXIT);

    ret = pthread_attr_setschedparam(&attr, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_setschedparam(NULL, &param);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    param.sched_priority = LOS_TASK_PRIORITY_LOWEST;
    ret = pthread_attr_setschedparam(&attr, &param);
    ICUNIT_GOTO_EQUAL(ret, ENOTSUP, ret, EXIT);

    ret = pthread_attr_setstacksize(&attr, (size_t)PTHREAD_STACK_MIN - 1U);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_attr_getdetachstate(NULL, &value);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getdetachstate(&attr, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getinheritsched(NULL, &value);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getschedpolicy(NULL, &value);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getschedpolicy(&attr, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getschedparam(NULL, &read);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getschedparam(&attr, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getstacksize(NULL, &stackSize);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);
    ret = pthread_attr_getstacksize(&attr, NULL);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

EXIT:
    ret = pthread_attr_destroy(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
}

VOID ItPosixPthread050(VOID)
{
    TEST_ADD_CASE("ItPosixPthread050", Testcase, TEST_LIB, TEST_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
#endif
