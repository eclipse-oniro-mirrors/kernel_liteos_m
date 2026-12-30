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


#include "It_posix_queue.h"

/* Summary: mq_open/mq_setattr/mq_getattr/mq_close(mqname); expects OK/(long, mqdes!=(mqd_t)-1. */
static UINT32 Testcase(VOID)
{
    CHAR mqname[MQUEUE_STANDARD_NAME_LENGTH] = "";
    mqd_t mqdes;
    struct mq_attr newAttr = {0};
    struct mq_attr oldAttr = {0};
    struct mq_attr chkAttr = {0};
    INT32 ret;

    ret = snprintf_s(mqname, MQUEUE_STANDARD_NAME_LENGTH, MQUEUE_STANDARD_NAME_LENGTH - 1,
                     "/mq055_%d", LOS_CurTaskIDGet());
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    mqdes = mq_open(mqname, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, NULL);
    ICUNIT_GOTO_NOT_EQUAL(mqdes, (mqd_t)-1, (UINTPTR)mqdes, EXIT1);

    (VOID)memset_s(&newAttr, sizeof(newAttr), 0, sizeof(newAttr));
    (VOID)memset_s(&oldAttr, sizeof(oldAttr), 0, sizeof(oldAttr));
    newAttr.mq_flags = (long)O_NONBLOCK;
    ret = mq_setattr(mqdes, &newAttr, &oldAttr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((long)(oldAttr.mq_flags & (long)O_NONBLOCK), 0,
                      (long)oldAttr.mq_flags, EXIT);

    (VOID)memset_s(&newAttr, sizeof(newAttr), 0, sizeof(newAttr));
    (VOID)memset_s(&oldAttr, sizeof(oldAttr), 0, sizeof(oldAttr));
    newAttr.mq_flags = 0;
    ret = mq_setattr(mqdes, &newAttr, &oldAttr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((long)(oldAttr.mq_flags & (long)O_NONBLOCK), (long)O_NONBLOCK,
                      (long)oldAttr.mq_flags, EXIT);

    (VOID)memset_s(&chkAttr, sizeof(chkAttr), 0, sizeof(chkAttr));
    ret = mq_getattr(mqdes, &chkAttr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL((long)(chkAttr.mq_flags & (long)O_NONBLOCK), 0,
                      (long)chkAttr.mq_flags, EXIT);

    ret = mq_close(mqdes);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT2);
    ret = mq_unlink(mqname);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT1);
    return LOS_OK;
EXIT:
    (VOID)mq_close(mqdes);
    (VOID)mq_unlink(mqname);
    goto EXIT1;
EXIT2:
    (VOID)mq_unlink(mqname);
EXIT1:
    return LOS_NOK;
}

VOID ItPosixQueue055(VOID)
{
    TEST_ADD_CASE("ItPosixQueue055", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
