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

/* Summary: mica_rpc_get_diag/mica_rpc_call(&d0); expects 1, fails=0. */
static UINT32 Testcase(VOID)
{
    uint8_t req[8] = "stress1!";
    uint8_t resp[8];
    uint32_t respLen = 0;
    struct mica_rpc_diag d0, d1;
    uint32_t delta_tx, delta_rx;
    int i, ret, fails = 0;

    mica_rpc_get_diag(&d0);
    for (i = 0; i < 1000; i++) {
        respLen = 0;
        ret = mica_rpc_call(RPC_FUNC_PING, req, 8, resp, sizeof(resp), &respLen, 8000);
        if (ret != 0 || respLen != 8) {
            dprintf("[StressRpc01] #%d ret=%d len=%u\n", i, ret, respLen);
            fails++;
            if (fails > 5) {
                break;
            }
        }
    }
    mica_rpc_get_diag(&d1);
    delta_tx = d1.tx_cnt - d0.tx_cnt;
    delta_rx = d1.rx_cnt - d0.rx_cnt;
    dprintf("[StressRpc01] done=%d fails=%d dTx=%u dRx=%u dDrop=%u dTmo=%u\n",
            i, fails, delta_tx, delta_rx,
            d1.drop_cnt - d0.drop_cnt, d1.timeout_cnt - d0.timeout_cnt);
    ICUNIT_GOTO_EQUAL(fails, 0, fails, EXIT);
    ICUNIT_GOTO_EQUAL((delta_tx >= (uint32_t)i), 1, (int)delta_tx, EXIT);
    ICUNIT_GOTO_EQUAL((delta_rx >= (uint32_t)i), 1, (int)delta_rx, EXIT);
    ICUNIT_GOTO_EQUAL(d1.drop_cnt - d0.drop_cnt, 0, (int)(d1.drop_cnt - d0.drop_cnt), EXIT);
    ICUNIT_GOTO_EQUAL(d1.timeout_cnt - d0.timeout_cnt, 0, (int)(d1.timeout_cnt - d0.timeout_cnt), EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsRpc301(VOID)
{
    TEST_ADD_CASE("ItMcsRpc301", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
