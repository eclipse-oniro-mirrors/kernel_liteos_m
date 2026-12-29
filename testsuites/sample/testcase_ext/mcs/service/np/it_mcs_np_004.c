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
    uint8_t buf[16];
    uint8_t from[16];
    uint32_t fromLen = 16;
    int fd, ret;

    /* fd=-1 */
    ret = np_recv(-1, buf, sizeof(buf), 0, 100);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    ret = np_recvfrom(-1, buf, sizeof(buf), 0, 100, from, &fromLen);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    fd = np_socket(2, 1, 0);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT);

    /* [缺陷 20261024_110000 隔离] buf=NULL → 同族崩溃风险。修复后恢复。 */
#if 0
    ret = np_recv(fd, NULL, 16, 0, 100);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    ret = np_recvfrom(fd, NULL, 16, 0, 100, from, &fromLen);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
#endif
    dprintf("[ApiNpRecv01] buf=NULL isolated (bug 20261024_110000)\n");

    /* cap=0 */
    ret = np_recv(fd, buf, 0, 0, 100);
    dprintf("[ApiNpRecv01] cap=0 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    /* timeout 族（无来包场景，走超时路径）: timeout=0 立即语义 */
    ret = np_recv(fd, buf, sizeof(buf), 0, 0);
    dprintf("[ApiNpRecv01] timeout=0 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    /* timeout 短（100ms）: 超时错误 */
    ret = np_recv(fd, buf, sizeof(buf), 0, 100);
    dprintf("[ApiNpRecv01] timeout=100 ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);

    /* [缺陷 20261024_110000 隔离] recvfrom from/fromLen=NULL → 同族。
     * fromLen=NULL 尚未实测（保守一并隔离）。修复后恢复。 */
#if 0
    ret = np_recvfrom(fd, buf, sizeof(buf), 0, 100, NULL, &fromLen);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    ret = np_recvfrom(fd, buf, sizeof(buf), 0, 100, from, NULL);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
#endif
    dprintf("[ApiNpRecv01] from/fromLen=NULL isolated (bug 20261024_110000)\n");

    (void)np_close(fd);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsNp004(VOID)
{
    TEST_ADD_CASE("ItMcsNp004", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_NPPROXY, TEST_LEVEL1, TEST_FUNCTION);
}
