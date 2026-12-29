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
#include "it_driver_uart.h"
#include "uart_drv.h"

#define UART_TEST_PORT 1

static UINT32 Testcase(VOID)
{
    uart_attr_t a;
    int i, ret, fails = 0;

    a.baudrate = 115200;
    a.data_bits = 8;
    a.parity = UART_PARITY_EVEN;
    a.stop_bits = 1;

    for (i = 0; i < 100; i++) {
        ret = uart_init(UART_TEST_PORT, &a);
        if (ret != 0) {
            dprintf("[StressUart02] #%d init=%d\n", i, ret);
            fails++;
            break;
        }
        ret = uart_deinit(UART_TEST_PORT);
        if (ret != 0) {
            dprintf("[StressUart02] #%d deinit=%d\n", i, ret);
            fails++;
            break;
        }
    }
    /* [问题 20261024_170000 已反馈] ResLeak 观测点：本轮预期 after-before==100
     * （每次 init 泄漏 1 mux）；缺陷修复后应==0。断言本轮 API 返回值全部正确，
     * 泄漏由框架 ResLeak 输出量化（不在此断言泄漏数——ResLeak 报告在用例外）。 */
    dprintf("[StressUart02] rounds=%d fails=%d (ResLeak delta expected: 100 pre-fix / 0 post-fix)\n", i, fails);
    ICUNIT_GOTO_EQUAL(fails, 0, fails, EXIT);
    return LOS_OK;
EXIT:
    (VOID)uart_deinit(UART_TEST_PORT);
    return LOS_NOK;
}

VOID ItDriverUart302(VOID)
{
    TEST_ADD_CASE("ItDriverUart302", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_UART, TEST_LEVEL2, TEST_FUNCTION);
}
