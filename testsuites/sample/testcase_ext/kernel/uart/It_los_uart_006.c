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
 * ItLosUart006 L0: hardware-range validation (post Modbus-RTU widening):
 * baud-range boundaries (23 lowest, 1500000 highest, 300 low band) and
 * newly legal line combos (E-2 / O-2 / N-1), MCR self-loopback.
 */

#include "It_los_uart.h"
#include "iCunit.h"
#include "osTest.h"

#define UART006_LEN 16U

/* one full cycle: init -> MCR loop -> roundtrip -> compare -> deinit;
 * returns UART_OK, or the first nonzero error/gap value seen. */
static UINT32 Uart006Roundtrip(UINT32 baudrate, uart_parity_t parity, UINT8 stopBits)
{
    uart_attr_t attr = UartTestAttrDefault();
    UINT8 txbuf[UART006_LEN];
    UINT8 rxbuf[UART006_LEN];
    UINT32 tmo = (UART006_LEN * 10U * 4000U) / baudrate + 100U;
    UINT32 ret;
    UINT32 got;
    UINT32 i;

    attr.baudrate = baudrate;
    attr.parity = parity;
    attr.stop_bits = stopBits;

    ret = (UINT32)uart_init(UART_TEST_PORT, &attr);
    if (ret != UART_OK) {
        return ret;
    }

    UartTestMcrLoopOn();
    for (i = 0; i < UART006_LEN; i++) {
        txbuf[i] = (UINT8)(i + 0xA5U);
    }

    ret = (UINT32)uart_write(UART_TEST_PORT, txbuf, UART006_LEN, (INT32)tmo);
    if (ret != UART006_LEN) {
        UartTestMcrLoopOff();
        (VOID)uart_deinit(UART_TEST_PORT);
        return (ret != 0U) ? ret : (UINT32)UART_ERR_BUSY;
    }

    got = 0;
    while (got < UART006_LEN) {
        ret = (UINT32)uart_read(UART_TEST_PORT, rxbuf + got,
                                (UINT16)(UART006_LEN - got), (INT32)tmo);
        if (ret == 0U) {
            break;
        }
        got += ret;
    }

    UartTestMcrLoopOff();
    (VOID)uart_deinit(UART_TEST_PORT);

    if (got != UART006_LEN) {
        return (UINT32)UART_ERR_PARAM;
    }
    for (i = 0; i < UART006_LEN; i++) {
        if (rxbuf[i] != txbuf[i]) {
            return (UINT32)UART_ERR_PARAM;
        }
    }
    return UART_OK;
}

/* Summary: UartCase006/UartTestAttrDefault/Uart006Roundtrip(VOID); expects UART_OK. */
static UINT32 UartCase006(VOID)
{
    UINT32 ret;
    uart_attr_t attr = UartTestAttrDefault();

    /* lowest baud (divisor 65222) must be accepted; no traffic - too slow */
    attr.baudrate = 23;
    ret = (UINT32)uart_init(UART_TEST_PORT, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);
    ret = (UINT32)uart_deinit(UART_TEST_PORT);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);

    /* highest baud: divisor 1, exact 1.5Mbps roundtrip */
    ret = Uart006Roundtrip(1500000, UART_PARITY_EVEN, 1);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);

    /* low band below the old 1200 floor: 300bps roundtrip */
    ret = Uart006Roundtrip(300, UART_PARITY_EVEN, 1);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);

    ret = Uart006Roundtrip(115200, UART_PARITY_EVEN, 2);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);
    ret = Uart006Roundtrip(115200, UART_PARITY_ODD, 2);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);
    ret = Uart006Roundtrip(115200, UART_PARITY_NONE, 1);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);

    return LOS_OK;
}

VOID ItLosUart006(VOID)
{
    TEST_ADD_CASE("ItLosUart006", UartCase006, TEST_LOS, TEST_FN_RK3568SDRV_UART, TEST_LEVEL0, TEST_FUNCTION);
}
