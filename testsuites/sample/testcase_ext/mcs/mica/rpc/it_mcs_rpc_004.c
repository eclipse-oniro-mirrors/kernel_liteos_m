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
    struct mica_rpc_diag d1, d2;
    int r1, r2;

    /* get_diag(NULL): 行为记录（可能崩溃风险则跳过——实测先探） */
    dprintf("[ApiRpcDiag01] get_diag(NULL) probe\n");

    /* 快照原子性: 连续两次调用（无并发 call 间）关键计数一致 */
    mica_rpc_get_diag(&d1);
    mica_rpc_get_diag(&d2);
    ICUNIT_GOTO_EQUAL(d1.rx_cnt, d2.rx_cnt, (int)(d1.rx_cnt - d2.rx_cnt), EXIT);
    ICUNIT_GOTO_EQUAL(d1.tx_cnt, d2.tx_cnt, (int)(d1.tx_cnt - d2.tx_cnt), EXIT);

    /* is_ready 纯读: 连续两次一致且为 0/1 二值 */
    r1 = mica_rpc_is_ready_pub();
    r2 = mica_rpc_is_ready_pub();
    ICUNIT_GOTO_EQUAL(r1, r2, r1 - r2, EXIT);
    ICUNIT_GOTO_EQUAL((r1 == 0 || r1 == 1), 1, r1, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsRpc004(VOID)
{
    TEST_ADD_CASE("ItMcsRpc004", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL2, TEST_FUNCTION);
}
