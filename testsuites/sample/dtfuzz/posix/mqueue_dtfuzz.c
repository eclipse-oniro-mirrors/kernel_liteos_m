/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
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
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* posix/mqueue_dtfuzz.c -- POSIX 消息队列 1 目标（移植 mq_open_getattr_setattr_send_receive_close_unlink）。
 * 队列名/flags 字节驱动；低频段覆盖满队列 EAGAIN 路径。 */

/* POSIX 目标依赖 musl+POSIX 适配面（LOSCFG_POSIX_API，WS63/hi3322=y）；
 * newlib kernel-only 板（qemu：libc.a 无 pthread 符号）不编译本组目标，
 * 同标准套件 TEST_ICUNIT_POSIX 的排除口径（见 testsuites/BUILD.gn 注释）。 */
#ifdef LOSCFG_POSIX_API
#include "dtfuzz.h"
#include "osTest.h"
#include <mqueue.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

static int PosixMqOneInput(const uint8_t *data, size_t size)
{
    if (size < 5) { return 0; }
    CHAR name[16];
    (VOID)snprintf(name, sizeof(name), "/fzq%d", data[0] % 8);
    CHAR msg[8] = {0};
    mqd_t mq = mq_open(name, O_CREAT | O_RDWR, 0644, NULL);
    if (mq == (mqd_t)-1) { return 0; }
    struct mq_attr attr;
    (VOID)mq_getattr(mq, &attr);
    attr.mq_flags = (DtfuzzRdU32(data, size, 0) & 1) ? O_NONBLOCK : 0;
    (VOID)mq_setattr(mq, &attr, NULL);
    (VOID)mq_send(mq, msg, 1, 0);
    (VOID)mq_receive(mq, msg, sizeof(msg), NULL);
    (VOID)mq_close(mq);
    (VOID)mq_unlink(name);
    if (data[4] & 1) { /* 满队列 → EAGAIN 错误分支 */
        struct mq_attr a2 = {0};
        a2.mq_maxmsg = 1;
        a2.mq_msgsize = 8;
        mqd_t m2 = mq_open("/fzfull", O_CREAT | O_RDWR | O_NONBLOCK, 0644, &a2);
        if (m2 != (mqd_t)-1) {
            CHAR b2[8] = {0};
            (VOID)mq_send(m2, b2, 8, 0);
            (VOID)mq_send(m2, b2, 8, 0);
            (VOID)mq_close(m2);
            (VOID)mq_unlink("/fzfull");
        }
    }
    return 0;
}
static const UINT8 kPosixMqSeed[] = { 0x00, 0, 0, 0, 0x00 };
static const DtfuzzTarget kPosixMq = {
    "posix_mqueue", PosixMqOneInput, kPosixMqSeed, sizeof(kPosixMqSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixMqueue, "ItDtfuzzPosixMqueue", kPosixMq, TEST_LIB, TEST_FN_COMPAT_POSIX)

VOID ItSuiteDtfuzzPosixMqueue(VOID)
{
    ItDtfuzzPosixMqueue();
}
#endif /* LOSCFG_POSIX_API */
