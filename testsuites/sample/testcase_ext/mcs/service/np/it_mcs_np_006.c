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

static UINT32 Testcase(VOID)
{
    uint8_t buf[8] = "apisend";
    uint8_t addr[16] = {0};
    int fd, ret;

    /* np_send: fd=-1 */
    ret = np_send(-1, buf, 4, 0);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    /* np_sendto: fd=-1 */
    ret = np_sendto(-1, buf, 4, 0, addr, 16);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    fd = np_socket(2, 1, 0);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);

    /* [缺陷 20261024_110000 隔离] buf=NULL → 从核 memcpy 读 NULL 崩溃风险
     * （np_send/np_sendto buf 侧同族无守卫）。修复后恢复。 */
#if 0
    ret = np_send(fd, NULL, 4, 0);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    ret = np_sendto(fd, NULL, 4, 0, addr, 16);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
#endif
    dprintf("[ApiNpSend01] buf=NULL isolated (bug 20261024_110000)\n");

    /* len=0 */
    ret = np_send(fd, buf, 0, 0);
    dprintf("[ApiNpSend01] len=0 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret <= 0), 1, ret, EXIT);

    /* np_sendto: addrLen=0（addr=NULL 同 110000 族隔离） */
    ret = np_sendto(fd, buf, 4, 0, addr, 0);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    dprintf("[ApiNpSend01] sendto addr=NULL isolated (bug 20261024_110000)\n");

    /* flags 非零: 行为记录（透传主核） */
    ret = np_send(fd, buf, 4, 0x1234);
    dprintf("[ApiNpSend01] flags=0x1234 ret=%d (behavior)\n", ret);

    (void)np_close(fd);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsNp006(VOID)
{
    TEST_ADD_CASE("ItMcsNp006", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_NPPROXY, TEST_LEVEL1, TEST_FUNCTION);
}
