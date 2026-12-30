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

/* Summary: a failing socket() on the slave core returns a negative errno; otherwise OK and fd != -1. */
static UINT32 Testcase(VOID)
{
    uint8_t addr[IT_NP_SOCKADDR_LEN];
    uint8_t buf[8] = "negtest";
    uint8_t rxb[16];
    int fd, fd2, ret;

    ItNpBuildAddr(addr, IT_NP_ECHO_IP0, IT_NP_ECHO_IP1,
                  IT_NP_ECHO_IP2, IT_NP_ECHO_IP3, IT_NP_ECHO_PORT_TCP);

    ret = np_socket(-1, 1, 0);
    dprintf("[NpNeg01] socket domain=-1 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    ret = np_socket(2, -1, 0);
    dprintf("[NpNeg01] socket type=-1 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    ret = np_connect(-1, addr, IT_NP_SOCKADDR_LEN);
    dprintf("[NpNeg01] connect fd=-1 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    ret = np_send(-1, buf, 4, 0);
    dprintf("[NpNeg01] send fd=-1 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    ret = np_recv(-1, rxb, sizeof(rxb), 0, 100);
    dprintf("[NpNeg01] recv fd=-1 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    ret = np_close(-1);
    dprintf("[NpNeg01] close fd=-1 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    fd = np_socket(2, 1, 0);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);
    ret = np_close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = np_send(fd, buf, 4, 0);
    dprintf("[NpNeg01] send closed-fd ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    ret = np_sendto(-1, buf, 4, 0, addr, IT_NP_SOCKADDR_LEN);
    dprintf("[NpNeg01] sendto fd=-1 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    {
        uint32_t fl = IT_NP_SOCKADDR_LEN;
        ret = np_recvfrom(-1, rxb, sizeof(rxb), 0, 100, addr, &fl);
        dprintf("[NpNeg01] recvfrom fd=-1 ret=%d\n", ret);
        ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    }

    fd2 = np_socket(2, 1, 0);
    ICUNIT_GOTO_NOT_EQUAL(fd2, -1, fd2, EXIT);
    {
        uint8_t bad[IT_NP_SOCKADDR_LEN];
        ItNpBuildAddr(bad, 127, 0, 0, 1, 1);
        ret = np_connect(fd2, bad, IT_NP_SOCKADDR_LEN);
        dprintf("[NpNeg01] connect refused ret=%d (expect <0)\n", ret);
        ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    }
    (void)np_close(fd2);

    fd2 = np_socket(2, 1, 0);
    ICUNIT_GOTO_NOT_EQUAL(fd2, -1, fd2, EXIT);
    ret = np_recv(fd2, rxb, sizeof(rxb), 0, 500);
    dprintf("[NpNeg01] recv idle-timeout ret=%d (expect <0)\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    (void)np_close(fd2);

    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsNp201(VOID)
{
    TEST_ADD_CASE("ItMcsNp201", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_NPPROXY, TEST_LEVEL1, TEST_FUNCTION);
}
