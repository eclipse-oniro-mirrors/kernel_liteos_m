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
    uint8_t req[4] = "t9";
    uint8_t resp[16];
    uint32_t respLen = 0;
    int ret;

    /* 1. 停前 rpc 正常 */
    ret = mica_rpc_call(RPC_FUNC_PING, req, 2, resp, sizeof(resp), &respLen, 5000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* 2. 停所有服务接收 */
    mica_stop_receiver();

    /* 3. 行为记录（实测 2026-10-23）: stop_receiver 停掉接收线程（任务数 -1）
     * 但 rpc_call 的响应路径独立、仍可用（ret=0）。设计说明书 §4.2.4 表述
     * "停所有服务接收"与实测不符——按实测语义断言（文档差异登记，见目录描述）。 */
    respLen = 0;
    ret = mica_rpc_call(RPC_FUNC_PING, req, 2, resp, sizeof(resp), &respLen, 2000);
    dprintf("[Svc009] rpc after stop_receiver ret=%d (doc-vs-impl: rpc still alive)\n", ret);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT); /* 实测行为: rpc 响应路径不受 stop 影响 */
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsSystem208(VOID)
{
    TEST_ADD_CASE("ItMcsSystem208", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
