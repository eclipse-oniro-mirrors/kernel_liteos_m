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

#define C5_PING_N  100
#define C5_TRIG_N  30

static volatile UINT32 g_c5PingOk;
static volatile UINT32 g_c5BackCalled;
static volatile UINT32 g_c5TrigFails;

static int C5Handler(uint32_t func_id, const void *req, uint32_t req_len,
                     void *resp, uint32_t resp_cap)
{
    uint32_t n;

    if (func_id != RPC_FUNC_E2E_HANDLER) {
        return -95; /* EOPNOTSUPP */
    }
    g_c5BackCalled++;
    n = (req_len < resp_cap) ? req_len : resp_cap;
    if (n > 0) {
        (void)memcpy_s(resp, resp_cap, req, n);
    }
    return (int)n;
}

static VOID C5TrigTask(UINT32 arg)
{
    struct {
        uint32_t handler_called;
        uint32_t echo_len;
        char echo[48];
    } tr;
    uint8_t req[8] = "c5-fwd!!";
    uint32_t trLen;
    int i, ret, fails = 0;

    (void)arg;
    for (i = 0; i < C5_TRIG_N; i++) {
        trLen = 0;
        (void)memset_s(&tr, sizeof(tr), 0, sizeof(tr));
        ret = mica_rpc_call(RPC_FUNC_E2E_TRIGGER, req, 8, &tr, sizeof(tr), &trLen, 8000);
        if (ret != 0 || tr.handler_called != 1 || tr.echo_len != 8 ||
            memcmp(tr.echo, req, 8) != 0) {
            dprintf("[Combo05] trig#%d ret=%d called=%u elen=%u\n",
                    i, ret, tr.handler_called, tr.echo_len);
            fails++;
            if (fails > 5) {
                break;
            }
        }
    }
    g_c5TrigFails = (UINT32)fails;
}

/* Summary: mica_rpc_register_handler/mica_rpc_call(C5Handler); expects OK, g_c5PingOk=C5_PING_N. */
static UINT32 Testcase(VOID)
{
    TSK_INIT_PARAM_S p = {0};
    UINT32 tid;
    UINT32 i;
    int ret;
    uint8_t req[4] = "c5p";
    uint8_t resp[8];
    uint32_t rl;

    g_c5PingOk = 0;
    g_c5BackCalled = 0;
    g_c5TrigFails = 0xFFFFFFFF;

    ret = mica_rpc_register_handler(C5Handler);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    p.pfnTaskEntry = (TSK_ENTRY_FUNC)C5TrigTask;
    p.pcName = "c5trig";
    p.usTaskPrio = 20;
    p.uwStackSize = 0x1000;
    ret = LOS_TaskCreate(&tid, &p);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* this task: forward PING, interleaved with reverse calls */
    for (i = 0; i < C5_PING_N; i++) {
        rl = 0;
        ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &rl, 8000);
        if (ret == 0) {
            g_c5PingOk++;
        } else {
            dprintf("[Combo05] ping#%u ret=%d\n", i, ret);
        }
    }
    for (i = 0; i < 3000; i++) {
        if (g_c5TrigFails != 0xFFFFFFFF) {
            break;
        }
        LOS_TaskDelay(10);
    }
    dprintf("[Combo05] pingOk=%u/%d trigFails=%u backCalled=%u/%d\n",
            g_c5PingOk, C5_PING_N, g_c5TrigFails, g_c5BackCalled, C5_TRIG_N);
    (VOID)LOS_TaskDelete(tid);
    ICUNIT_GOTO_EQUAL(g_c5PingOk, C5_PING_N, (int)g_c5PingOk, EXIT);
    ICUNIT_GOTO_EQUAL(g_c5TrigFails, 0, (int)g_c5TrigFails, EXIT);
    ICUNIT_GOTO_EQUAL(g_c5BackCalled, C5_TRIG_N, (int)g_c5BackCalled, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsCombo405(VOID)
{
    TEST_ADD_CASE("ItMcsCombo405", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
