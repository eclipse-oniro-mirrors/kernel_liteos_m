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
/* ItMcsNp208: UDP echo round-trip through the master stack to the PC echo server
 * PRECONDITION: the master netproxy worker is running. */
#include "it_mcs.h"

/* Summary: memcmp(buf); expects OK/(int)sizeof(payload)/payload, fd >= 0=1. */
static UINT32 Testcase(VOID)
{
    uint8_t addr[IT_NP_SOCKADDR_LEN];
    uint8_t payload[32];
    uint8_t buf[64];
    uint8_t from[IT_NP_SOCKADDR_LEN];
    uint32_t fromLen = sizeof(from);
    uint32_t i;
    int fd;
    int ret;

    for (i = 0; i < sizeof(payload); i++) {
        payload[i] = (uint8_t)(i + 1);
    }
    fd = np_socket(2, 2, 0);
    ICUNIT_GOTO_EQUAL(fd >= 0, 1, fd, EXIT);

    ItNpBuildAddr(addr, IT_NP_ECHO_IP0, IT_NP_ECHO_IP1,
                  IT_NP_ECHO_IP2, IT_NP_ECHO_IP3, IT_NP_ECHO_PORT_UDP);
    ret = np_sendto(fd, payload, sizeof(payload), 0, addr, sizeof(addr));
    ICUNIT_GOTO_EQUAL(ret, (int)sizeof(payload), ret, EXIT);

    ret = np_recvfrom(fd, buf, sizeof(buf), 0, 3000, from, &fromLen);
    ICUNIT_GOTO_EQUAL(ret, (int)sizeof(payload), ret, EXIT);
    ICUNIT_GOTO_EQUAL(memcmp(buf, payload, sizeof(payload)), 0, 1, EXIT);

    ret = np_close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    if (fd >= 0) {
        (void)np_close(fd);
    }
    return LOS_NOK;
}

VOID ItMcsNp208(VOID)
{
    TEST_ADD_CASE("ItMcsNp208", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_NPPROXY, TEST_LEVEL0, TEST_FUNCTION);
}
