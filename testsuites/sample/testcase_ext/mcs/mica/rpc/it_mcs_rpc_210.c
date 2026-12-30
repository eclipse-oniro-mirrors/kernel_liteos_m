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

/* Summary: mica_rpc_call(RPC_FUNC_PING); expects OK, respLen=lens[i]. */
static UINT32 Testcase(VOID)
{
    static const uint32_t lens[] = {446, 447, 448, 449, 450, 900};
    static uint8_t req[900];
    static uint8_t resp[900];
    uint32_t respLen = 0;
    uint32_t i, j;
    int ret;

    for (i = 0; i < sizeof(req); i++) {
        req[i] = (uint8_t)(i & 0xff);
    }
    for (i = 0; i < sizeof(lens) / sizeof(lens[0]); i++) {
        respLen = 0;
        (void)memset_s(resp, sizeof(resp), 0, sizeof(resp));
        ret = mica_rpc_call(RPC_FUNC_PING, req, lens[i],
                            resp, sizeof(resp), &respLen, 8000);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
        ICUNIT_GOTO_EQUAL(respLen, lens[i], respLen, EXIT);
        for (j = 0; j < lens[i]; j++) {
            if (resp[j] != req[j]) {
                ICUNIT_GOTO_EQUAL(1, 0, (int)j, EXIT);
            }
        }
    }
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsRpc210(VOID)
{
    TEST_ADD_CASE("ItMcsRpc210", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL0, TEST_FUNCTION);
}
