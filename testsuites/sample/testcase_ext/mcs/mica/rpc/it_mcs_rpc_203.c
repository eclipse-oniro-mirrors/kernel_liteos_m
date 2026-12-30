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
/* ItMcsRpc203: RPC_FUNC_PING 448-byte round-trip (RPC_MAX_PAYLOAD boundary)
 * PRECONDITION: the master netproxy worker (netproxy_demo) is running. */
#include "it_mcs.h"

/* Summary: mica_rpc_call(RPC_FUNC_PING); expects OK/req, respLen=sizeof(req). */
static UINT32 Testcase(VOID)
{
    uint8_t req[RPC_MAX_PAYLOAD];
    uint8_t resp[RPC_MAX_PAYLOAD];
    uint32_t respLen = 0;
    uint32_t i;
    int ret;

    for (i = 0; i < sizeof(req); i++) {
        req[i] = (uint8_t)(i & 0xFF);
    }
    ret = mica_rpc_call(RPC_FUNC_PING, req, sizeof(req),
                        resp, sizeof(resp), &respLen, 3000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(respLen, sizeof(req), respLen, EXIT);
    ICUNIT_GOTO_EQUAL(memcmp(resp, req, sizeof(req)), 0, 1, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsRpc203(VOID)
{
    TEST_ADD_CASE("ItMcsRpc203", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL0, TEST_FUNCTION);
}
