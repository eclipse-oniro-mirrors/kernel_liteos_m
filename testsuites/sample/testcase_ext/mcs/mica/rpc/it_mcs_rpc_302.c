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

static volatile UINT32 g_srpcN[2];
static volatile UINT32 g_srpcTurn;

static VOID SrpcTask(UINT32 arg)
{
    uint8_t req[4] = "ab";
    uint8_t resp[8];
    uint32_t respLen = 0;
    int i, ret;

    for (i = 0; i < 500; i++) {
        /* 交替令牌（契约内串行化：同一时刻仅一方 call） */
        while (g_srpcTurn != arg) {
            LOS_TaskDelay(1);
        }
        respLen = 0;
        ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &respLen, 8000);
        if (ret == 0) {
            g_srpcN[arg]++;
        }
        g_srpcTurn = (arg == 0) ? 1 : 0;
    }
}

static UINT32 Testcase(VOID)
{
    TSK_INIT_PARAM_S p = {0};
    UINT32 tid;
    UINT32 i;
    int ret;

    g_srpcN[0] = 0;
    g_srpcN[1] = 0;
    g_srpcTurn = 0;

    p.pfnTaskEntry = (TSK_ENTRY_FUNC)SrpcTask;
    p.pcName = "srpcB";
    p.usTaskPrio = 20;
    p.uwStackSize = 0x1000;
    p.uwArg = 1;
    ret = LOS_TaskCreate(&tid, &p);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 本任务当 A 方 */
    for (i = 0; i < 500; i++) {
        while (g_srpcTurn != 0) {
            LOS_TaskDelay(1);
        }
        {
            uint8_t req[4] = "cd";
            uint8_t resp[8];
            uint32_t respLen = 0;

            ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &respLen, 8000);
            if (ret == 0) {
                g_srpcN[0]++;
            }
        }
        g_srpcTurn = 1;
    }
    /* 等 B 方收尾 */
    for (i = 0; i < 3000; i++) {
        if (g_srpcN[1] == 500) {
            break;
        }
        LOS_TaskDelay(10);
    }
    dprintf("[StressRpc02] A=%u B=%u\n", g_srpcN[0], g_srpcN[1]);
    ICUNIT_GOTO_EQUAL(g_srpcN[0], 500, (int)g_srpcN[0], EXIT);
    ICUNIT_GOTO_EQUAL(g_srpcN[1], 500, (int)g_srpcN[1], EXIT);
    (VOID)LOS_TaskDelete(tid);
    return LOS_OK;
EXIT:
    (VOID)LOS_TaskDelete(tid);
    return LOS_NOK;
}

VOID ItMcsRpc302(VOID)
{
    TEST_ADD_CASE("ItMcsRpc302", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
