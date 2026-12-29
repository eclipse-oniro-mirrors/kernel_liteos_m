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
#include "it_mcs.h"

/* 用例简要描述: ItMcsNp007 np_shutdown 半关写端后发送失败且不关闭 fd */
static UINT32 Testcase(VOID)
{
    uint8_t echo[IT_NP_SOCKADDR_LEN];
    uint8_t buf[4] = {0x11, 0x22, 0x33, 0x44};
    int fd = -1;
    int ret;

    ItNpBuildAddr(echo, IT_NP_ECHO_IP0, IT_NP_ECHO_IP1, IT_NP_ECHO_IP2,
                  IT_NP_ECHO_IP3, IT_NP_ECHO_PORT_TCP);
    fd = np_socket(2, 1, 0); /* AF_INET, SOCK_STREAM */
    ICUNIT_GOTO_EQUAL(fd >= 0, 1, fd, EXIT);
    ret = np_connect(fd, echo, IT_NP_SOCKADDR_LEN);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = np_shutdown(fd, 1); /* SHUT_WR：只关写端 */
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* 半关写端后 send 应失败（主核 EPIPE 转回），fd 本身仍可关闭 */
    ret = np_send(fd, buf, sizeof(buf), 0);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    ret = np_close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    /* 关闭后再 close：主核 EBADF 转回（半关不改变 fd 生命周期） */
    ret = np_close(fd);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    fd = -1;
    return LOS_OK;
EXIT:
    if (fd >= 0) {
        (void)np_close(fd);
    }
    return LOS_NOK;
}

VOID ItMcsNp007(VOID)
{
    TEST_ADD_CASE("ItMcsNp007", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_NPPROXY, TEST_LEVEL0, TEST_FUNCTION);
}
