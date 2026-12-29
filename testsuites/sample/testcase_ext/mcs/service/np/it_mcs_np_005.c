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

/* 用例简要描述: ItMcsNp005 np_select 多路就绪与超时三态及 fd 位图宏 */
static UINT32 Testcase(VOID)
{
    uint8_t echo[IT_NP_SOCKADDR_LEN];
    uint8_t buf[4] = {0x11, 0x22, 0x33, 0x44};
    np_fd_set rd;
    int udp1 = -1;
    int ret;

    ItNpBuildAddr(echo, IT_NP_ECHO_IP0, IT_NP_ECHO_IP1, IT_NP_ECHO_IP2,
                  IT_NP_ECHO_IP3, IT_NP_ECHO_PORT_UDP);
    udp1 = np_socket(2, 2, 0); /* AF_INET, SOCK_DGRAM */
    ICUNIT_GOTO_EQUAL(udp1 >= 0, 1, udp1, EXIT);
    ret = np_sendto(udp1, buf, sizeof(buf), 0, echo, IT_NP_SOCKADDR_LEN);
    ICUNIT_GOTO_EQUAL(ret, 4, ret, EXIT);

    LOS_TaskDelay(60); /* 500Hz tick：约 120ms 等 echo 回包落接收队列 */

    NP_FD_ZERO(&rd);
    NP_FD_SET(udp1, &rd);
    ret = np_select(udp1 + 1, &rd, NULL, NULL, 1000);
    ICUNIT_GOTO_EQUAL(ret >= 1, 1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(NP_FD_ISSET(udp1, &rd), 1, udp1, EXIT);

    NP_FD_CLR(udp1, &rd);
    ICUNIT_GOTO_EQUAL(NP_FD_ISSET(udp1, &rd), 0, 0, EXIT);

    /* nfds=0 且三个集合全空：纯超时等待，应精确返回 0 */
    ret = np_select(0, NULL, NULL, NULL, 200);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = np_close(udp1);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    udp1 = -1;
    return LOS_OK;
EXIT:
    if (udp1 >= 0) {
        (void)np_close(udp1);
    }
    return LOS_NOK;
}

VOID ItMcsNp005(VOID)
{
    TEST_ADD_CASE("ItMcsNp005", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_NPPROXY, TEST_LEVEL0, TEST_FUNCTION);
}
