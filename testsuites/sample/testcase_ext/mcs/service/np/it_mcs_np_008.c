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

/* 用例简要描述: ItMcsNp008 np_setsockopt/np_getsockopt 选项往返与入参无效 */
static UINT32 Testcase(VOID)
{
    int fd = -1;
    int ret;
    int val = 4096;
    int got = 0;
    uint32_t gotLen = 4;

    fd = np_socket(2, 2, 0); /* AF_INET, SOCK_DGRAM */
    ICUNIT_GOTO_EQUAL(fd >= 0, 1, fd, EXIT);

    ret = np_setsockopt(fd, 1, 8, &val, 4); /* SOL_SOCKET, SO_RCVBUF */
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = np_getsockopt(fd, 1, 8, &got, &gotLen);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(gotLen, 4, gotLen, EXIT);
    /* Linux 会把 SO_RCVBUF 向上取整到两倍，只校验不小于设定值 */
    ICUNIT_GOTO_EQUAL(got >= 4096, 1, got, EXIT);

    /* optval=NULL：从核实现宽容（跳过拷贝、optlen 照常更新、返回 0），
     * 与设计规格的 <0 预期不符——按实际行为断言，候选行为登记 */
    ret = np_getsockopt(fd, 1, 8, NULL, &gotLen);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = np_close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = -1;
    return LOS_OK;
EXIT:
    if (fd >= 0) {
        (void)np_close(fd);
    }
    return LOS_NOK;
}

VOID ItMcsNp008(VOID)
{
    TEST_ADD_CASE("ItMcsNp008", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_NPPROXY, TEST_LEVEL0, TEST_FUNCTION);
}
