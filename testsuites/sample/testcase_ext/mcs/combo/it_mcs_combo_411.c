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

#define C11_DOWN_N 100
#define C11_PING_N 100

static volatile UINT32 g_c11CbCnt;
static volatile UINT32 g_c11PingOk;
static volatile UINT32 g_c11DownFails;

static VOID C11UmtCb(const void *data, int data_len, void *priv)
{
    (void)data; (void)priv;
    if (data_len > 0) {
        g_c11CbCnt++;
    }
}

static VOID C11DownTask(UINT32 arg)
{
    uint8_t r[8];
    uint32_t rl;
    int i, ret, fails = 0;

    (void)arg;
    for (i = 0; i < C11_DOWN_N; i++) {
        rl = 0;
        ret = mica_rpc_call(RPC_FUNC_E2E_UMT_DOWN, NULL, 0, r, sizeof(r), &rl, 8000);
        if (ret != 0) {
            dprintf("[Combo11] down#%d ret=%d\n", i, ret);
            fails++;
            if (fails > 5) {
                break;
            }
        }
        LOS_TaskDelay(2); /* space the downlink frames so the callback really interleaves with ping replies */
    }
    g_c11DownFails = (UINT32)fails;
}

/* Summary: mica_umt_register_rcv_cb/mica_rpc_call/mica_umt_unregister_rcv_cb; expects OK, g_c11PingOk=C11_PING_N. */
static UINT32 Testcase(VOID)
{
    TSK_INIT_PARAM_S p = {0};
    UINT32 tid;
    UINT32 i;
    int ret;
    uint8_t req[4] = "c11p";
    uint8_t resp[8];
    uint32_t rl;

    g_c11CbCnt = 0;
    g_c11PingOk = 0;
    g_c11DownFails = 0xFFFFFFFF;

    ret = mica_umt_register_rcv_cb(C11UmtCb, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    p.pfnTaskEntry = (TSK_ENTRY_FUNC)C11DownTask;
    p.pcName = "c11down";
    p.usTaskPrio = 20;
    p.uwStackSize = 0x1000;
    ret = LOS_TaskCreate(&tid, &p);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT_CB);

    /* this task: PING stream (replies and umt downlink frames are dispatched by the same receive thread) */
    for (i = 0; i < C11_PING_N; i++) {
        rl = 0;
        ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &rl, 8000);
        if (ret == 0) {
            g_c11PingOk++;
        } else {
            dprintf("[Combo11] ping#%u ret=%d\n", i, ret);
        }
        LOS_TaskDelay(2);
    }
    for (i = 0; i < 3000; i++) {
        if (g_c11DownFails != 0xFFFFFFFF) {
            break;
        }
        LOS_TaskDelay(10);
    }
    for (i = 0; i < 100 && g_c11CbCnt < C11_DOWN_N; i++) {
        LOS_TaskDelay(10);
    }
    dprintf("[Combo11] pingOk=%u/%d downFails=%u cbCnt=%u/%d\n",
            g_c11PingOk, C11_PING_N, g_c11DownFails, g_c11CbCnt, C11_DOWN_N);
    (VOID)LOS_TaskDelete(tid);
    (VOID)mica_umt_unregister_rcv_cb();
    ICUNIT_GOTO_EQUAL(g_c11PingOk, C11_PING_N, (int)g_c11PingOk, EXIT);
    ICUNIT_GOTO_EQUAL(g_c11DownFails, 0, (int)g_c11DownFails, EXIT);
    ICUNIT_GOTO_EQUAL(g_c11CbCnt, C11_DOWN_N, (int)g_c11CbCnt, EXIT);
    return LOS_OK;
EXIT_CB:
    (VOID)mica_umt_unregister_rcv_cb();
EXIT:
    return LOS_NOK;
}

VOID ItMcsCombo411(VOID)
{
    TEST_ADD_CASE("ItMcsCombo411", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
