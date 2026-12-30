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

static volatile int g_rpc009CntA;
static volatile int g_rpc009CntB;

static int Handler009A(uint32_t func_id, const void *req, uint32_t req_len,
                       void *resp, uint32_t resp_cap)
{
    (void)req; (void)req_len;
    if (func_id != RPC_FUNC_E2E_HANDLER) {
        return -95;
    }
    g_rpc009CntA++;
    if (resp_cap >= 4) {
        (void)memcpy_s(resp, resp_cap, "A", 1);
        return 1;
    }
    return 0;
}

static int Handler009B(uint32_t func_id, const void *req, uint32_t req_len,
                       void *resp, uint32_t resp_cap)
{
    (void)req; (void)req_len;
    if (func_id != RPC_FUNC_E2E_HANDLER) {
        return -95;
    }
    g_rpc009CntB++;
    if (resp_cap >= 4) {
        (void)memcpy_s(resp, resp_cap, "B", 1);
        return 1;
    }
    return 0;
}

/* Summary: mica_rpc_register_handler/mica_rpc_call(Handler009A); expects OK, g_rpc009CntA=1. */
static UINT32 Testcase(VOID)
{
    struct {
        uint32_t handler_called;
        uint32_t echo_len;
        char echo[48];
    } tr;
    uint32_t trLen = 0;
    int ret;

    g_rpc009CntA = 0;
    g_rpc009CntB = 0;

    ret = mica_rpc_register_handler(Handler009A);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (void)memset_s(&tr, sizeof(tr), 0, sizeof(tr));
    ret = mica_rpc_call(RPC_FUNC_E2E_TRIGGER, "T1", 2, &tr, sizeof(tr), &trLen, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_rpc009CntA, 1, g_rpc009CntA, EXIT);

    ret = mica_rpc_register_handler(Handler009B);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    (void)memset_s(&tr, sizeof(tr), 0, sizeof(tr));
    ret = mica_rpc_call(RPC_FUNC_E2E_TRIGGER, "T2", 2, &tr, sizeof(tr), &trLen, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_rpc009CntA, 1, g_rpc009CntA, EXIT);
    ICUNIT_GOTO_EQUAL(g_rpc009CntB, 1, g_rpc009CntB, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsRpc209(VOID)
{
    TEST_ADD_CASE("ItMcsRpc209", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
