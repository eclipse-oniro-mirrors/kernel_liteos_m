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

/* 用例简要描述: ItMcsNp202 np 用例打 server 内置 echo（UDP 7000/TCP 7001——原 0 覆盖的
 * udp/tcp_echo_thread 路径；主核 IP 从从核 np 视角=对端协议栈可达（server 进程回显） */
#include "it_mcs.h"

static UINT32 Testcase(VOID)
{
    uint8_t addr[IT_NP_SOCKADDR_LEN];
    uint8_t buf[23] = "np-srv-echo-23B!!!!!!!";
    uint8_t rxb[32];
    int fd, ret;

    /* server 的 UDP echo 监听 :7000（np_connect 由主核执行 → 打主核本机即达） */
    ItNpBuildAddr(addr, 127, 0, 0, 1, 7000);
    fd = np_socket(2, 2, 0);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);

    ret = np_sendto(fd, buf, 23, 0, addr, IT_NP_SOCKADDR_LEN);
    ICUNIT_GOTO_EQUAL(ret, 23, ret, EXIT);

    {
        uint32_t fl = IT_NP_SOCKADDR_LEN;
        ret = np_recvfrom(fd, rxb, sizeof(rxb), 0, 3000, addr, &fl);
        ICUNIT_GOTO_EQUAL(ret, 23, ret, EXIT);
        ICUNIT_GOTO_EQUAL(memcmp(rxb, buf, 23), 0, 1, EXIT);
    }
    (void)np_close(fd);
    dprintf("[NpSrvEcho01] UDP :7000 echo roundtrip 23B ok\n");

    /* TCP echo :7001 */
    ItNpBuildAddr(addr, 127, 0, 0, 1, 7001);
    fd = np_socket(2, 1, 0);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = np_connect(fd, addr, IT_NP_SOCKADDR_LEN);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = np_send(fd, buf, 23, 0);
    ICUNIT_GOTO_EQUAL(ret, 23, ret, EXIT);
    ret = np_recv(fd, rxb, sizeof(rxb), 0, 3000);
    ICUNIT_GOTO_EQUAL(ret, 23, ret, EXIT);
    ICUNIT_GOTO_EQUAL(memcmp(rxb, buf, 23), 0, 1, EXIT);
    (void)np_close(fd);
    dprintf("[NpSrvEcho01] TCP :7001 echo roundtrip 23B ok\n");

    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsNp202(VOID)
{
    TEST_ADD_CASE("ItMcsNp202", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_NPPROXY, TEST_LEVEL1, TEST_FUNCTION);
}
