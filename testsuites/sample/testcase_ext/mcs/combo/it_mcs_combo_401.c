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

#define C1_PING_N 200
#define C1_TTY_N  300

static volatile UINT32 g_c1PingOk;
static volatile UINT32 g_c1PingFail;

static VOID C1PingTask(UINT32 arg)
{
    uint8_t req[4] = "c1p";
    uint8_t resp[8];
    uint32_t rl;
    int i, ret;

    (void)arg;
    for (i = 0; i < C1_PING_N; i++) {
        rl = 0;
        ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &rl, 8000);
        if (ret == 0) {
            g_c1PingOk++;
        } else {
            g_c1PingFail++;
            dprintf("[Combo01] ping#%d ret=%d\n", i, ret);
            if (g_c1PingFail >= 5) {
                break; /* rpc circuit breaker: running all 200 x 8 s would starve the waiter */
            }
        }
    }
}

static UINT32 g_c1Tid = LOS_ERRNO_TSK_ID_INVALID; /* force the reclaim on the EXIT path (a zombie would hold the rpc semaphore) */

/* Summary: mica_service_is_ready/mica_rpc_get_diag/mica_tty_send(MICA_SERVICE_TTY);); expects OK/1, fails=0. */
static UINT32 Testcase(VOID)
{
    struct mica_rpc_diag d0, d1;
    TSK_INIT_PARAM_S p = {0};
    UINT32 tid;
    UINT32 i;
    int ret, fails = 0;
    uint8_t msg[64];

    for (i = 0; i < 64; i++) {
        msg[i] = 'a' + (i % 26);
    }
    /* PRECONDITION: tty is ready (before that, send returns 0 and the frame is dropped, as in the tty cases) */
    {
        int wait;
        for (wait = 0; wait < 100 && !mica_service_is_ready(MICA_SERVICE_TTY); wait++) {
            LOS_TaskDelay(10);
        }
    }
    g_c1PingOk = 0;
    g_c1PingFail = 0;
    mica_rpc_get_diag(&d0);

    p.pfnTaskEntry = (TSK_ENTRY_FUNC)C1PingTask;
    p.pcName = "c1ping";
    p.usTaskPrio = 20;
    p.uwStackSize = 0x1000;
    ret = LOS_TaskCreate(&tid, &p);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    g_c1Tid = tid;

    /* this task: tty traffic */
    for (i = 0; i < C1_TTY_N; i++) {
        ret = mica_tty_send(msg, 64);
        if (ret != 64) {
            dprintf("[Combo01] tty#%u ret=%d\n", i, ret);
            fails++;
            if (fails > 5) {
                break;
            }
        }
    }
    /* Wait for the ping task to finish: only after its function returned may it be deleted. Force-deleting a
     * task that holds the rpc single-flight lock loses the lock for good, and the next np_connect or
     * mica_rpc_call hangs in sem_wait. The upper bound is the remaining frames after the breaker times their
     * per-frame timeout, plus margin. */
    {
        UINT32 done_target = C1_PING_N;
        for (i = 0; i < 6000; i++) { /* up to 60 s (5 failures to trip the breaker, plus margin) */
            if (g_c1PingOk + g_c1PingFail >= done_target ||
                g_c1PingFail >= 5) {
                break;
            }
            LOS_TaskDelay(10);
        }
        LOS_TaskDelay(100); /* closing margin: the last frame's reply and the task's return path */
    }
    mica_rpc_get_diag(&d1);
    dprintf("[Combo01] ttyFails=%d pingOk=%u/%d pingFail=%u dTx=%u dRx=%u dTo=%u dDrop=%u\n",
            fails, g_c1PingOk, C1_PING_N, g_c1PingFail,
            d1.tx_cnt - d0.tx_cnt, d1.rx_cnt - d0.rx_cnt,
            d1.timeout_cnt - d0.timeout_cnt, d1.drop_cnt - d0.drop_cnt);
    (VOID)LOS_TaskDelete(g_c1Tid);
    g_c1Tid = LOS_ERRNO_TSK_ID_INVALID;
    ICUNIT_GOTO_EQUAL(fails, 0, fails, EXIT);
    ICUNIT_GOTO_EQUAL(g_c1PingOk, C1_PING_N, (int)g_c1PingOk, EXIT);
    /* Assert the tx/rx deltas against a lower bound: the host liveness thread injects 3 frames every 2 s
     * (2 ping and 1 stat, see mcs_test_server.c liveness_thread), which is environment noise; timeout and
     * drop must be 0. */
    ICUNIT_GOTO_EQUAL((d1.tx_cnt - d0.tx_cnt) >= C1_PING_N, 1, (int)(d1.tx_cnt - d0.tx_cnt), EXIT);
    ICUNIT_GOTO_EQUAL((d1.rx_cnt - d0.rx_cnt) >= C1_PING_N, 1, (int)(d1.rx_cnt - d0.rx_cnt), EXIT);
    ICUNIT_GOTO_EQUAL(d1.timeout_cnt - d0.timeout_cnt, 0, (int)(d1.timeout_cnt - d0.timeout_cnt), EXIT);
    ICUNIT_GOTO_EQUAL(d1.drop_cnt - d0.drop_cnt, 0, (int)(d1.drop_cnt - d0.drop_cnt), EXIT);
    return LOS_OK;
EXIT:
    /* On an assertion failure leave early: wait for the ping task to finish (at most 8.5 s, the single
     * rpc_call timeout bound) before deleting it, so the rpc single-flight semaphore is back; a zombie
     * holding the lock hangs the next case. */
    if (g_c1Tid != LOS_ERRNO_TSK_ID_INVALID) {
        UINT32 w;
        for (w = 0; w < 850; w++) {
            if (g_c1PingOk + g_c1PingFail >= C1_PING_N) {
                break;
            }
            LOS_TaskDelay(10);
        }
        (VOID)LOS_TaskDelete(g_c1Tid);
        g_c1Tid = LOS_ERRNO_TSK_ID_INVALID;
    }
    return LOS_NOK;
}

VOID ItMcsCombo401(VOID)
{
    TEST_ADD_CASE("ItMcsCombo401", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
