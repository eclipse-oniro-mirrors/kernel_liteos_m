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

/*
 * ItLosUart003 L0: MCR self-loopback data roundtrip (no wiring)
 */

#include "It_los_uart.h"
#include "iCunit.h"
#include "osTest.h"

/* Summary: UartCase003/UartTestAttrDefault/UartTestMcrLoopOn; expects UART_OK/UART_TEST_LEN, got=UART_TEST_LEN. */
static UINT32 UartCase003(VOID)
{
    UINT32 ret;
    UINT32 i;
    UINT32 got;
    uart_attr_t attr = UartTestAttrDefault();
    UINT8 txbuf[UART_TEST_LEN];
    UINT8 rxbuf[UART_TEST_LEN];

    ret = (UINT32)uart_init(UART_TEST_PORT, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);

    UartTestMcrLoopOn();

    for (i = 0; i < UART_TEST_LEN; i++) {
        txbuf[i] = (UINT8)(i + 1);
    }

    ret = (UINT32)uart_write(UART_TEST_PORT, txbuf, UART_TEST_LEN, 200);
    if (ret != (UINT32)UART_TEST_LEN) {
        UartTestMcrLoopOff();
        (VOID)uart_deinit(UART_TEST_PORT);
        ICUNIT_ASSERT_EQUAL(ret, UART_TEST_LEN, ret);
        return LOS_OK;
    }

    got = 0;
    while (got < UART_TEST_LEN) {
        ret = (UINT32)uart_read(UART_TEST_PORT, rxbuf + got,
                                (UINT16)(UART_TEST_LEN - got), 200);
        if (ret <= 0) {
            break;
        }
        got += (UINT32)ret;
    }

    UartTestMcrLoopOff();
    (VOID)uart_deinit(UART_TEST_PORT);

    ICUNIT_ASSERT_EQUAL(got, UART_TEST_LEN, got);
    for (i = 0; i < UART_TEST_LEN; i++) {
        if (rxbuf[i] != txbuf[i]) {
            ICUNIT_ASSERT_EQUAL(rxbuf[i], txbuf[i], i);
            break;
        }
    }

    return LOS_OK;
}

VOID ItLosUart003(VOID)
{
    TEST_ADD_CASE("ItLosUart003", UartCase003, TEST_LOS, TEST_FN_RK3568SDRV_UART, TEST_LEVEL0, TEST_FUNCTION);
}
