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

/* Summary: mica_rpc_call(RPC_FUNC_EXEC_UMT_); expects OK, ok.ok=1. */
static UINT32 Testcase(VOID)
{
    struct rpc_exec_umt_ctx_create_args ca = {0, 0} ;
    struct rpc_exec_umt_register_args ra = {0};
    struct rpc_exec_umt_ret_resp rr;
    struct rpc_exec_umt_ok_resp ok;
    uint32_t rl = 0;
    int ret;

    (void)memset_s(&rr, sizeof(rr), 0, sizeof(rr));
    (void)memset_s(&ok, sizeof(ok), 0, sizeof(ok));
    ret = mica_rpc_call(RPC_FUNC_EXEC_UMT_CTX_CREATE, &ca, sizeof(ca), &ok, sizeof(ok), &rl, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(ok.ok, 1, ok.ok, EXIT);

    ra.null_cb = 1;
    ret = mica_rpc_call(RPC_FUNC_EXEC_UMT_REGISTER, &ra, sizeof(ra), &rr, sizeof(rr), &rl, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rr.ret < 0, 1, rr.ret, EXIT);

    ra.null_cb = 0;
    ret = mica_rpc_call(RPC_FUNC_EXEC_UMT_REGISTER, &ra, sizeof(ra), &rr, sizeof(rr), &rl, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rr.ret, 0, rr.ret, EXIT);

    ret = mica_rpc_call(RPC_FUNC_EXEC_UMT_REGISTER, &ra, sizeof(ra), &rr, sizeof(rr), &rl, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rr.ret < 0, 1, rr.ret, EXIT);

    ret = mica_rpc_call(RPC_FUNC_EXEC_UMT_UNREGISTER, NULL, 0, &rr, sizeof(rr), &rl, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rr.ret, 0, rr.ret, EXIT);

    ret = mica_rpc_call(RPC_FUNC_EXEC_UMT_UNREGISTER, NULL, 0, &rr, sizeof(rr), &rl, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rr.ret < 0, 1, rr.ret, EXIT);

    ret = mica_rpc_call(RPC_FUNC_EXEC_UMT_REGISTER, &ra, sizeof(ra), &rr, sizeof(rr), &rl, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rr.ret, 0, rr.ret, EXIT);

    (void)mica_rpc_call(RPC_FUNC_EXEC_UMT_CTX_DESTROY, NULL, 0, &ok, sizeof(ok), &rl, 5000);
    return LOS_OK;
EXIT:
    (void)mica_rpc_call(RPC_FUNC_EXEC_UMT_CTX_DESTROY, NULL, 0, &ok, sizeof(ok), &rl, 5000);
    return LOS_NOK;
}

VOID ItMcsUmt202(VOID)
{
    TEST_ADD_CASE("ItMcsUmt202", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICASVC, TEST_LEVEL0, TEST_FUNCTION);
}
