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
    uint8_t req[4] = "api2";
    uint8_t resp[16];
    uint32_t respLen = 0;
    int ret;

    /* timeout=0: 立即返回语义（实测记录：超时错误或立即成功） */
    respLen = 0;
    ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &respLen, 0);
    dprintf("[ApiRpcCall02] timeout=0 ret=%d\n", ret);

    /* timeout=1: 极短超时（可能超时错误也可能赶上回复） */
    respLen = 0;
    ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &respLen, 1);
    dprintf("[ApiRpcCall02] timeout=1 ret=%d\n", ret);

    /* 负 timeout（非 -1）: 行为记录 */
    respLen = 0;
    ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &respLen, -5);
    dprintf("[ApiRpcCall02] timeout=-5 ret=%d\n", ret);

    /* 对照: 正常 timeout 成功 */
    respLen = 0;
    ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &respLen, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsRpc002(VOID)
{
    TEST_ADD_CASE("ItMcsRpc002", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL2, TEST_FUNCTION);
}
