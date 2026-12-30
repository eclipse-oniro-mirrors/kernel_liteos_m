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

/* Summary: Uart; expects OK/-2/-1/... */
static UINT32 Testcase(VOID)
{
    uart_attr_t a;
    uint8_t buf[16];
    int32_t ret;

    a.baudrate = 115200;
    a.data_bits = 8;
    a.parity = UART_PARITY_EVEN; /* valid line settings E-1 (N requires 2 stop bits) */
    a.stop_bits = 1;

    /* before-init state family */
    ret = uart_read(UART_TEST_PORT, buf, 16, 100);
    ICUNIT_GOTO_EQUAL(ret, -2, ret, EXIT);
    ret = uart_write(UART_TEST_PORT, buf, 16, 100);
    ICUNIT_GOTO_EQUAL(ret, -2, ret, EXIT);

    ret = uart_init(UART_TEST_PORT, &a);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* buf=NULL -> -1 */
    ret = uart_read(UART_TEST_PORT, NULL, 16, 100);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ret = uart_write(UART_TEST_PORT, NULL, 16, 100);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    /* timeout<0 -> -4 */
    ret = uart_read(UART_TEST_PORT, buf, 16, -1);
    ICUNIT_GOTO_EQUAL(ret, -4, ret, EXIT);
    ret = uart_write(UART_TEST_PORT, buf, 16, -1);
    ICUNIT_GOTO_EQUAL(ret, -4, ret, EXIT);

    /* timeout=0 is non-blocking: no data reads 0 bytes */
    ret = uart_read(UART_TEST_PORT, buf, 16, 0);
    dprintf("[ApiUartRw01] nonblock read ret=%d (expect 0)\n", ret);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* control: writing 16 bytes returns 16 (no loopback, TX goes to the pin) */
    ret = uart_write(UART_TEST_PORT, buf, 16, 1000);
    ICUNIT_GOTO_EQUAL(ret, 16, ret, EXIT);

    (VOID)uart_deinit(UART_TEST_PORT);
    return LOS_OK;
EXIT:
    (VOID)uart_deinit(UART_TEST_PORT);
    return LOS_NOK;
}

VOID ItDriverUart005(VOID)
{
    TEST_ADD_CASE("ItDriverUart005", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_UART, TEST_LEVEL1, TEST_FUNCTION);
}
