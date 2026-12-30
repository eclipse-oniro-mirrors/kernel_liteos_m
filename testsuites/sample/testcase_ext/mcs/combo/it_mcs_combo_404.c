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

#define C4_PING_N 50

/* Summary: mica_rpc_call(RPC_FUNC_E2E_TTY_E); expects OK, fails=0. */
static UINT32 Testcase(VOID)
{
    uint8_t req[4] = "c4p";
    uint8_t resp[8];
    uint32_t rl;
    UINT32 i;
    int ret, fails = 0, to = 0;

    /* make the host inject "help" into the tty pty (a long command; the tty shell runs in a dedicated prio-20 task) */
    rl = 0;
    ret = mica_rpc_call(RPC_FUNC_E2E_TTY_EXEC, NULL, 0, resp, sizeof(resp), &rl, 5000);
    dprintf("[Combo04] tty-exec inject ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* start the PING loop at once, 20 ms apart, to widen the window over the command execution (about 1 s) */
    for (i = 0; i < C4_PING_N; i++) {
        rl = 0;
        ret = mica_rpc_call(RPC_FUNC_PING, req, 4, resp, sizeof(resp), &rl, 8000);
        if (ret == 0) {
            continue;
        }
        fails++;
        if (ret == -110) { /* -ETIMEDOUT: a sign that D14 is not fully fixed */
            to++;
        }
        dprintf("[Combo04] ping#%u ret=%d\n", i, ret);
        LOS_TaskDelay(20);
    }
    dprintf("[Combo04] fails=%d timeouts=%d/%d (console grep '[tty] exec done' as evidence)\n",
            fails, to, C4_PING_N);
    ICUNIT_GOTO_EQUAL(fails, 0, fails, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsCombo404(VOID)
{
    TEST_ADD_CASE("ItMcsCombo404", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL1, TEST_FUNCTION);
}
