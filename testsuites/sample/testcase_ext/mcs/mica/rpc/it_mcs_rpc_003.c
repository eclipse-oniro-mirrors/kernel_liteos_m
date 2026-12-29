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
    uint8_t req[8] = "cap8byte";
    uint8_t resp[64];
    uint32_t respLen = 0;
    int ret;

    /* PING 回显 8B: cap 恰好 == 响应长（8） */
    respLen = 0;
    (void)memset_s(resp, sizeof(resp), 0, sizeof(resp));
    ret = mica_rpc_call(RPC_FUNC_PING, req, 8, resp, 8, &respLen, 5000);
    dprintf("[ApiRpcCall03] cap==8 ret=%d respLen=%u\n", ret, respLen);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(respLen, 8, respLen, EXIT);

    /* cap 比响应小 1（7）: 截断语义（实测记录 respLen 与返回） */
    respLen = 0;
    (void)memset_s(resp, sizeof(resp), 0, sizeof(resp));
    ret = mica_rpc_call(RPC_FUNC_PING, req, 8, resp, 7, &respLen, 5000);
    dprintf("[ApiRpcCall03] cap=7 ret=%d respLen=%u (truncation)\n", ret, respLen);

    /* cap 超大（64）: 正常 */
    respLen = 0;
    ret = mica_rpc_call(RPC_FUNC_PING, req, 8, resp, sizeof(resp), &respLen, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(respLen, 8, respLen, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsRpc003(VOID)
{
    TEST_ADD_CASE("ItMcsRpc003", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
