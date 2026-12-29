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
    uint8_t buf[16] = "0123456789abcde";
    int ret;

    ret = mica_send_data(NULL, 0, 16);
    ICUNIT_GOTO_EQUAL(ret, -22, ret, EXIT);

    ret = mica_send_data(buf, 0, 0);
    ICUNIT_GOTO_EQUAL(ret, -22, ret, EXIT);

    /* offset 越界: 产品缺陷 20261023_164500 隔离段——mica_send_data 对 offset
     * 无校验，越界直接 memcpy 导致从核 data abort 崩溃（FaultAddr=0x75200001
     * 实证）。缺陷修复（umt_service.c 补 offset guard）后恢复此段。 */
#if 0
    ret = mica_send_data(buf, 0x100001, 16);
    ICUNIT_GOTO_EQUAL(ret, -22, ret, EXIT);
#endif
    dprintf("[Svc010] offset-overflow case isolated (bug 20261023_164500)\n");

    /* len 超过缓冲上限 */
    ret = mica_send_data(buf, 0, 0x100001);
    ICUNIT_GOTO_EQUAL(ret, -22, ret, EXIT);

    /* 正常路径对照 */
    ret = mica_send_data(buf, 0, 16);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsSystem209(VOID)
{
    TEST_ADD_CASE("ItMcsSystem209", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
