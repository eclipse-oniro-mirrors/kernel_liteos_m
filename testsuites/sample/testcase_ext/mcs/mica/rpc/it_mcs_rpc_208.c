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

static volatile int g_rpc008Called;
static char g_rpc008Echo[64];
static volatile uint32_t g_rpc008EchoLen;

static int Handler008(uint32_t func_id, const void *req, uint32_t req_len,
                      void *resp, uint32_t resp_cap)
{
    uint32_t n;

    if (func_id != RPC_FUNC_E2E_HANDLER) {
        return -95;
    }
    g_rpc008Called++;
    n = (req_len < sizeof(g_rpc008Echo)) ? req_len : sizeof(g_rpc008Echo);
    if (n > 0) {
        (void)memcpy_s(g_rpc008Echo, sizeof(g_rpc008Echo), req, n);
    }
    g_rpc008EchoLen = n;
    n = (n < resp_cap) ? n : resp_cap;
    if (n > 0) {
        (void)memcpy_s(resp, resp_cap, req, n);
    }
    return (int)n;
}

/* Summary: mica_rpc_register_handler/mica_rpc_call(Handler008); expects OK, tr.handler_called=1. */
static UINT32 Testcase(VOID)
{
    struct {
        uint32_t handler_called;
        uint32_t echo_len;
        char echo[48];
    } tr;
    uint32_t trLen = 0;
    int ret;

    ret = mica_rpc_register_handler(Handler008);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    g_rpc008Called = 0;
    (void)memset_s(&tr, sizeof(tr), 0, sizeof(tr));
    ret = mica_rpc_call(RPC_FUNC_E2E_TRIGGER, "PING-008", 8,
                        &tr, sizeof(tr), &trLen, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(tr.handler_called, 1, tr.handler_called, EXIT);
    ICUNIT_GOTO_EQUAL(g_rpc008Called, 1, g_rpc008Called, EXIT);
    ICUNIT_GOTO_EQUAL(tr.echo_len, 8, tr.echo_len, EXIT);
    if (memcmp(tr.echo, "PING-008", 8) != 0) {
        ICUNIT_GOTO_EQUAL(1, 0, -1, EXIT);
    }
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsRpc208(VOID)
{
    TEST_ADD_CASE("ItMcsRpc208", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL0, TEST_FUNCTION);
}
