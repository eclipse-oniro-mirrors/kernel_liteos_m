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

/*
 */

#include <securec.h>
#include "posix_test.h"
#include <mqueue.h>
#include <fcntl.h>
#include "kernel_test.h"
#include "log.h"

#define MQUEUE_STANDARD_NAME_LENGTH 52
#define MQUEUE_NO_ERROR 0
#define MQUEUE_SEND_STRING_TEST "mq_test"
#define MQUEUE_SHORT_ARRAY_LENGTH strlen(MQUEUE_SEND_STRING_TEST)

static unsigned int GetRandom(unsigned int max)
{
    if (max == 0 || max == 1) {
        return 1;
    }
    return (rand() % max) + 1;
}

extern const int MQ_NAME_LEN;

extern const int MQ_MSG_SIZE;

extern const int MQ_MAX_MSG;

/* @brief Tests testMqUnlinkClose001. */
LITE_TEST_CASE(MqueueFuncTestSuite, testMqUnlinkClose001, Function | MediumTest | Level2)
{
    mqd_t queue = (mqd_t)-1, queueNew = (mqd_t)-1;
    char qName[MQ_NAME_LEN];
    int ret;

    sprintf_s(qName, MQ_NAME_LEN, "testMqUnlinkClose_%d", GetRandom(10000));

    errno = 0;
    queue = mq_open(qName, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, NULL);
    ICUNIT_GOTO_NOT_EQUAL(queue, (mqd_t)-1, queue, EXIT);

    errno = 0;
    ret = mq_unlink(qName);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINTR, errno, EXIT);

    errno = 0;
    ret = mq_close(queue);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    queue = (mqd_t)-1;

    errno = 0;
    queue = mq_open(qName, O_RDWR, S_IRUSR | S_IWUSR, NULL);
    ICUNIT_GOTO_EQUAL(queue, (mqd_t)-1, queue, EXIT);
    ICUNIT_GOTO_EQUAL(errno, ENOENT, errno, EXIT);

    errno = 0;
    queueNew = mq_open(qName, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, NULL);
    ICUNIT_GOTO_NOT_EQUAL(queueNew, (mqd_t)-1, queueNew, EXIT);

    (VOID)mq_unlink(qName);
    errno = 0;
    ret = mq_close(queueNew);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    queueNew = (mqd_t)-1;

    return 0;

EXIT:
    if (queue != (mqd_t)-1) {
        (VOID)mq_unlink(qName);
        (VOID)mq_close(queue);
        queue = (mqd_t)-1;
    }
    if (queueNew != (mqd_t)-1) {
        (VOID)mq_unlink(qName);
        (VOID)mq_close(queueNew);
        queueNew = (mqd_t)-1;
    }
    return 0;
}

/* @brief Tests testMqOpenAttr001. */
LITE_TEST_CASE(MqueueFuncTestSuite, testMqOpenAttr001, Function | MediumTest | Level2)
{
    struct mq_attr attr = {0};
    struct mq_attr getAttr = {0};
    char qName[MQ_NAME_LEN];
    mqd_t queue = (mqd_t)-1;
    int ret;

    sprintf_s(qName, MQ_NAME_LEN, "testMqOpenAttr_%d", GetRandom(10000));

    errno = 0;
    attr.mq_flags = 0;
    attr.mq_maxmsg = 65536; /* 65536: USHRT_MAX + 1 */
    attr.mq_msgsize = MQ_MSG_SIZE;
    attr.mq_curmsgs = 0;
    queue = mq_open(qName, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, &attr);
    ICUNIT_GOTO_EQUAL(queue, (mqd_t)-1, queue, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    errno = 0;
    attr.mq_maxmsg = MQ_MAX_MSG;
    attr.mq_msgsize = 65532;
    queue = mq_open(qName, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, &attr);
    ICUNIT_GOTO_EQUAL(queue, (mqd_t)-1, queue, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    errno = 0;
    attr.mq_maxmsg = 0;
    attr.mq_msgsize = MQ_MSG_SIZE;
    queue = mq_open(qName, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, &attr);
    ICUNIT_GOTO_EQUAL(queue, (mqd_t)-1, queue, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    errno = 0;
    attr.mq_maxmsg = MQ_MAX_MSG;
    attr.mq_msgsize = 0;
    queue = mq_open(qName, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, &attr);
    ICUNIT_GOTO_EQUAL(queue, (mqd_t)-1, queue, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    errno = 0;
    queue = mq_open(qName, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, NULL);
    ICUNIT_GOTO_NOT_EQUAL(queue, (mqd_t)-1, queue, EXIT);
    errno = 0;
    ret = mq_getattr(queue, &getAttr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(getAttr.mq_maxmsg, MQ_MAX_MSG, getAttr.mq_maxmsg, EXIT);
    ICUNIT_GOTO_EQUAL(getAttr.mq_msgsize, MQ_MSG_SIZE, getAttr.mq_msgsize, EXIT);
    ICUNIT_GOTO_EQUAL(getAttr.mq_curmsgs, 0, getAttr.mq_curmsgs, EXIT);
    ICUNIT_GOTO_EQUAL(getAttr.mq_flags & O_RDWR, O_RDWR, getAttr.mq_flags, EXIT);
    (VOID)mq_close(queue);
    queue = (mqd_t)-1;
    (VOID)mq_unlink(qName);

    errno = 0;
    attr.mq_maxmsg = 2;
    attr.mq_msgsize = 16;
    attr.mq_curmsgs = 5;
    queue = mq_open(qName, O_CREAT | O_RDWR, S_IRUSR | S_IWUSR, &attr);
    ICUNIT_GOTO_NOT_EQUAL(queue, (mqd_t)-1, queue, EXIT);
    errno = 0;
    ret = mq_getattr(queue, &getAttr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(getAttr.mq_maxmsg, 2, getAttr.mq_maxmsg, EXIT);
    ICUNIT_GOTO_EQUAL(getAttr.mq_msgsize, 16, getAttr.mq_msgsize, EXIT);
    ICUNIT_GOTO_EQUAL(getAttr.mq_curmsgs, 0, getAttr.mq_curmsgs, EXIT);
    (VOID)mq_close(queue);
    queue = (mqd_t)-1;
    (VOID)mq_unlink(qName);

EXIT:
    if (queue != (mqd_t)-1) {
        (VOID)mq_close(queue);
        queue = (mqd_t)-1;
    }
    (VOID)mq_unlink(qName);
    return 0;
}

void PosixMqueueFuncTestExt(void)
{
    RUN_ONE_TESTCASE_M(testMqUnlinkClose001, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testMqOpenAttr001, TEST_FN_COMPAT_POSIX);
    return;
}
