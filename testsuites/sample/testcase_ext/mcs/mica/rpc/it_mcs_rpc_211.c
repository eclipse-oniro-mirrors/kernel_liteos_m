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
    struct mica_rpc_diag d0, d1;
    uint8_t req[8] = "diag11";
    uint8_t resp[16];
    uint32_t respLen = 0;
    uint32_t delta_rx, delta_tx;
    int i, ret;

    mica_rpc_get_diag(&d0);
    for (i = 0; i < 5; i++) {
        respLen = 0;
        ret = mica_rpc_call(RPC_FUNC_PING, req, sizeof(req),
                            resp, sizeof(resp), &respLen, 5000);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }
    mica_rpc_get_diag(&d1);
    delta_rx = d1.rx_cnt - d0.rx_cnt;
    delta_tx = d1.tx_cnt - d0.tx_cnt;
    /* 5 次请求 + 5 次响应都走 rpc 端点: rx 增量含响应帧。从核视角:
     * tx = 发出的请求(5), rx = 收到的响应(5)。 */
    ICUNIT_GOTO_EQUAL(delta_tx, 5, (int)delta_tx, EXIT);
    ICUNIT_GOTO_EQUAL(delta_rx, 5, (int)delta_rx, EXIT);
    ICUNIT_GOTO_EQUAL(d1.timeout_cnt - d0.timeout_cnt, 0, (int)(d1.timeout_cnt - d0.timeout_cnt), EXIT);
    ICUNIT_GOTO_EQUAL(d1.drop_cnt - d0.drop_cnt, 0, (int)(d1.drop_cnt - d0.drop_cnt), EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsRpc211(VOID)
{
    TEST_ADD_CASE("ItMcsRpc211", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
